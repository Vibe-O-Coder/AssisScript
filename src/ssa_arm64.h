/* ARM64 (Linux and macOS) emitter of the SSA backend.
 *
 * Construction, passes and register allocation are shared with x86_64
 * (ssa.h); this file only swaps the register pools in and turns allocated SSA
 * into AArch64 instructions. The ABI matches arm64_emit.h, so SSA and
 * accumulator functions call each other freely:
 *   - stack entry (f->label): arguments pushed left to right, 16 bytes each,
 *     result in x0 (f64 as bits); it loads them into the argument registers
 *     and falls into the register entry;
 *   - register entry (f->ssa_label), used by SSA callers: arguments in x4-x9
 *     (`self` first, f64 as bits).
 * Allocation: x4-x15 (caller-saved) and x19-x26, x28 (callee-saved, saved by
 * the function that uses them) for integers and references; d2-d7, d16-d31
 * for f64, and d8-d15 (callee-saved) for f64 values live across a call.
 * Scratch registers, never allocated: x0-x3 (x3 carries the runtime state into
 * runtime routines), x16 and x17 (address arithmetic), d0 and d1. x18 is the
 * platform register, x27 the runtime state, x29 the frame pointer.
 * The accumulator functions only touch x0-x3, x16, x17 and x19-x22 (which
 * they save), and the runtime and C functions follow AAPCS64, so values in
 * x19-x26, x28 and d8-d15 survive every call. */
static const int ssa_a64_arg_regs[6]={4,5,6,7,8,9};
static const int ssa_a64_callee_regs[9]={19,20,21,22,23,24,25,26,28};
static const int ssa_a64_any_regs[21]={4,5,6,7,8,9,10,11,12,13,14,15,19,20,21,22,23,24,25,26,28};
static const int ssa_a64_fp_regs[22]={2,3,4,5,6,7,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31};
static const int ssa_a64_fp_callee_regs[8]={8,9,10,11,12,13,14,15};
static void ssa_arm64_select(void){
    ssa_arg_regs=ssa_a64_arg_regs;ssa_callee_regs=ssa_a64_callee_regs;ssa_any_regs=ssa_a64_any_regs;ssa_xmm_regs=ssa_a64_fp_regs;ssa_xcallee_regs=ssa_a64_fp_callee_regs;
    ssa_ncallee=9;ssa_nany=21;ssa_nxmm=22;ssa_nxcallee=8;
}
/* Every value kind and form this emitter knows. Anything else (a kind added
 * later for x86_64 only, say) keeps the function in the accumulator. */
static bool ssa_arm64_supported(void){
    /* Aggregates in registers (flat functions and calls, try_new) are x86_64 only. */
    if(S->flat)return false;
    for(int i=0;i<S->values.n;i++){
        SsaValue *v=SV(i);if(v->dead||v->replaced>=0||(v->block>=0&&!SB(v->block)->reachable))continue;
        if(v->flat||(v->kind==SV_ALLOC&&v->op))return false;
        if(v->kind==SV_PRINT&&v->mode)return false;   /* assert message on stderr: x86_64 only */
        if(ssa_f32(v->ty)||ssa_f32(v->aty))return false;   /* f32 as bits in a general register: x86_64 only */
        if(v->kind==SV_CALL&&v->flat&&!v->callee)return false;
        switch(v->kind){
        case SV_CONST:case SV_PARAM:case SV_PHI:case SV_BIN:case SV_NEG:case SV_NOT:case SV_LNOT:case SV_STR:
        case SV_CAST:case SV_LOAD:case SV_STORE:case SV_NULLCHK:case SV_BOUNDCHK:case SV_DROP:case SV_ALLOC:case SV_RTALLOC:break;
        case SV_CALL:if(v->mode!=SC_DIRECT&&v->mode!=SC_VIRTUAL)return false;if(!v->callee||(v->nargs>6&&v->mode==SC_DIRECT&&v->callee->ssa))return false;break;
        case SV_PRINT:for(int a=0;a<v->nargs;a++){int t=SV(v->args[a])->type;if(t!=ST_STR&&t!=ST_F64&&t!=ST_BOOL&&t!=ST_REF&&t!=ST_INT)return false;if(t==ST_STR&&SV(v->args[a])->kind!=SV_STR)return false;}break;
        default:return false;   /* includes kinds added later (SV_ADDR, SV_PTRADD, SV_PART...) */
        }
        if(v->type!=ST_INT&&v->type!=ST_BOOL&&v->type!=ST_VOID&&v->type!=ST_STR&&v->type!=ST_F64&&v->type!=ST_REF)return false;
    }
    return true;
}
/* ---- encoding helpers ---- */
/* B.cond, CBZ and CBNZ to a label: 19-bit word offset at bit 5 (fix kind 3). */
static void y_fix19(uint32_t ins,int label){ArmFix *f=mem(sizeof(*f));f->at=code.n;f->label=label;f->kind=3;f->reg=0;push(&arm_fixes,f);a_ins(ins);}
static void y_bcond(int cc,int label){y_fix19(0x54000000u|(unsigned)cc,label);}
static void y_cbz(int reg,int label){y_fix19(0xb4000000u|(unsigned)reg,label);}
typedef struct {int label,reason;Token *site;} YTrap;
static YTrap *y_traps;static int y_ntraps,y_trap_cap;
/* Branch to a shared cold stub that raises `reason` at `site`. */
static int y_trap(int reason,Token *site){
    for(int i=0;i<y_ntraps;i++)if(y_traps[i].reason==reason&&y_traps[i].site==site)return y_traps[i].label;
    if(y_ntraps==y_trap_cap){y_trap_cap=y_trap_cap?y_trap_cap*2:16;y_traps=realloc(y_traps,(size_t)y_trap_cap*sizeof(*y_traps));if(!y_traps)fatal("memória insuficiente");}
    YTrap *t=&y_traps[y_ntraps++];t->label=new_label();t->reason=reason;t->site=site;return t->label;
}
static void y_fmov_dx(int d,int x){a_ins(0x9e670000u|((unsigned)x<<5)|(unsigned)d);}
static void y_fmov_xd(int x,int d){a_ins(0x9e660000u|((unsigned)d<<5)|(unsigned)x);}
static void y_fmov_dd(int d,int n){if(d!=n)a_ins(0x1e604000u|((unsigned)n<<5)|(unsigned)d);}
/* Load or store a d register at base+offset. */
static void y_dmem(bool load,int d,int base,int offset){
    if(offset< -256||offset>255){a_add(16,base,offset);base=16;offset=0;}
    a_ins((load?0xfc400000u:0xfc000000u)|(((unsigned)offset&511)<<12)|((unsigned)base<<5)|(unsigned)d);
}
static void y_slot(bool load,int reg,int slot){a_mem(load,reg,29,ssa_disp(slot),8);}
static void y_norm(Type t,int r){
    if(!ssa_narrow(t))return;int bits=scalar_bytes(t)*8;bool sign=t.kind==TY_I8||t.kind==TY_I16||t.kind==TY_I32;
    a_ins((sign?0x93400000u:0xd3400000u)|((unsigned)(bits-1)<<10)|((unsigned)r<<5)|(unsigned)r);
}
static void y_cset(int reg,int cc){a_ins(0x9a9f07e0u|((unsigned)(cc^1)<<12)|(unsigned)reg);}
/* ---- value locations ---- */
/* GPR value, or the bits of an f64 value. */
static void y_get(int reg,int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_CONST)a_imm(reg,v->imm);
    else if(v->kind==SV_STR)a_address(reg,string_label(v->text,v->length));
    else if(v->reg>=0&&v->type==ST_F64)y_fmov_xd(reg,v->reg);
    else if(v->reg>=0)a_mov(reg,v->reg);
    else if(v->slot>=0)y_slot(true,reg,v->slot);
    else fatal("SSA: valor sem posição");
}
static void y_put(int value,int reg){
    SsaValue *v=SV(value);if(!ssa_needs_location(v))return;
    if(v->reg>=0&&v->type==ST_F64)y_fmov_dx(v->reg,reg);
    else if(v->reg>=0)a_mov(v->reg,reg);else y_slot(false,reg,v->slot);
}
static void y_dget(int d,int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_CONST){if(!v->imm)a_ins(0x9e6703e0u|(unsigned)d);else{a_imm(16,v->imm);y_fmov_dx(d,16);}}
    else if(v->reg>=0)y_fmov_dd(d,v->reg);
    else if(v->slot>=0)y_dmem(true,d,29,ssa_disp(v->slot));
    else fatal("SSA: valor sem posição");
}
static void y_dput(int value,int d){
    SsaValue *v=SV(value);if(!ssa_needs_location(v))return;
    if(v->reg>=0)y_fmov_dd(v->reg,d);else y_dmem(false,d,29,ssa_disp(v->slot));
}
static int y_reg_of(int value,int scratch){SsaValue *v=SV(value);if(v->kind!=SV_CONST&&v->kind!=SV_STR&&v->reg>=0&&v->type!=ST_F64)return v->reg;y_get(scratch,value);return scratch;}
static int y_dreg_of(int value,int scratch){SsaValue *v=SV(value);if(v->kind!=SV_CONST&&v->reg>=0)return v->reg;y_dget(scratch,value);return scratch;}
/* cmp reg, value (immediate forms when the constant fits 12 bits). */
static void y_cmp_value(int reg,int value){
    uint64_t k;
    if(ssa_is_const(value,&k)){
        if(k<4096){a_ins(0xf100001fu|((unsigned)k<<10)|((unsigned)reg<<5));return;}
        if(-k<4096){a_ins(0xb100001fu|((unsigned)-k<<10)|((unsigned)reg<<5));return;}
    }
    a_cmp(reg,y_reg_of(value,1));
}
static int y_swap_cc(int cc){switch(cc){case 11:return 12;case 12:return 11;case 13:return 10;case 10:return 13;case 3:return 8;case 8:return 3;case 9:return 2;case 2:return 9;default:return cc;}}
/* Set the flags of a compare and return its condition. f64 conditions are
 * false on NaN, except !=. */
static int y_compare(SsaValue *c){
    int a=c->a,b=c->b,op=c->op;
    if(SV(a)->type==ST_F64){
        int l=y_dreg_of(a,0),r=y_dreg_of(b,1);a_ins(0x1e602000u|((unsigned)r<<16)|((unsigned)l<<5));
        return op=='<'?4:op==T_LE?9:op=='>'?12:op==T_GE?10:op==T_EQ?0:1;
    }
    int cc=a_cc(op,ssa_unsigned(c->aty));
    if((SV(a)->kind==SV_CONST)&&SV(b)->kind!=SV_CONST){int t=a;a=b;b=t;cc=y_swap_cc(cc);}
    y_cmp_value(y_reg_of(a,0),b);return cc;
}
/* [base + index*scale + disp] access of `ty` with register `reg` (a d
 * register when fp). */
static void y_access(bool store,Type ty,bool fp,int reg,int base,int index,int scale,int32_t disp){
    int size=floating(ty)?8:value_size(ty);uint32_t op;
    if(fp)op=store?0xfc000000u:0xfc400000u;
    else if(store)op=size==8?0xf8000000u:size==4?0xb8000000u:size==2?0x78000000u:0x38000000u;
    else{
        bool sign=!ty.depth;
        op=size==8?0xf8400000u:size==4?(sign&&ty.kind==TY_I32?0xb8800000u:0xb8400000u):size==2?(sign&&ty.kind==TY_I16?0x78800000u:0x78400000u):(sign&&ty.kind==TY_I8?0x38800000u:0x38400000u);
    }
    if(index>=0){
        if(disp==0&&(scale==size||scale==1)){a_ins(op|0x00206800u|(scale==size&&size>1?1u<<12:0)|((unsigned)index<<16)|((unsigned)base<<5)|(unsigned)reg);return;}
        a_ins(0x8b000000u|((unsigned)ssa_log2(scale)<<10)|((unsigned)index<<16)|((unsigned)base<<5)|17u);base=17;
    }
    if(disp>=-256&&disp<=255){a_ins(op|(((unsigned)disp&511)<<12)|((unsigned)base<<5)|(unsigned)reg);return;}
    if(disp>=0&&disp%size==0&&disp/size<4096){a_ins((op|0x01000000u)|((unsigned)(disp/size)<<10)|((unsigned)base<<5)|(unsigned)reg);return;}
    a_imm(16,(uint64_t)(int64_t)disp);a_ins(0x8b000000u|(16u<<16)|((unsigned)base<<5)|17u);a_ins(op|(17u<<5)|(unsigned)reg);
}
/* Base in its register or x1, index in its register or x2 (a constant index
 * folds into the displacement). */
static void y_memory_operand(SsaValue *v,int *base,int *index,int32_t *disp){
    *disp=(int32_t)v->imm;*index=-1;
    if(v->b>=0){
        SsaValue *i=SV(v->b);
        if(i->kind==SV_CONST&&x_fits32(i->imm)&&x_fits32((uint64_t)((int64_t)i->imm*v->scale+*disp)))*disp=(int32_t)((int64_t)i->imm*v->scale+*disp);
        else *index=y_reg_of(v->b,2);
    }
    *base=y_reg_of(v->a,1);
}
/* ---- parallel moves: x0 (or d0) breaks cycles, x1 copies memory ---- */
static void y_emit_move(SsaMove *m,bool fp){
    int sr=ssa_move_src_reg(m),ss=ssa_move_src_slot(m);
    if(m->dst_reg>=0){
        if(fp){if(sr>=0)y_fmov_dd(m->dst_reg,sr);else if(ss>=0)y_dmem(true,m->dst_reg,29,ssa_disp(ss));else y_dget(m->dst_reg,m->src);}
        else{if(sr>=0)a_mov(m->dst_reg,sr);else if(ss>=0)y_slot(true,m->dst_reg,ss);else y_get(m->dst_reg,m->src);}
        return;
    }
    if(sr>=0){if(fp)y_dmem(false,sr,29,ssa_disp(m->dst_slot));else y_slot(false,sr,m->dst_slot);return;}
    if(ss>=0){if(ss!=m->dst_slot){y_slot(true,1,ss);y_slot(false,1,m->dst_slot);}return;}
    if(!SV(m->src)->imm&&SV(m->src)->kind==SV_CONST){y_slot(false,31,m->dst_slot);return;}
    y_get(1,m->src);y_slot(false,1,m->dst_slot);
}
static void y_parallel(SsaMove *moves,int n,bool fp){
    int pending=0;
    for(int i=0;i<n;i++){
        SsaMove *m=&moves[i];int sr=ssa_move_src_reg(m),ss=ssa_move_src_slot(m);
        if((m->dst_reg>=0&&sr==m->dst_reg)||(m->dst_slot>=0&&m->dst_reg<0&&ss==m->dst_slot))continue;
        moves[pending++]=*m;
    }
    n=pending;bool *done=mem((size_t)(n?n:1));
    for(int left=n;left>0;){
        bool progress=false;
        for(int i=0;i<n;i++){
            if(done[i])continue;bool blocked=false;
            for(int j=0;j<n&&!blocked;j++)if(j!=i&&!done[j]&&ssa_move_reads(&moves[j],&moves[i]))blocked=true;
            if(blocked)continue;
            y_emit_move(&moves[i],fp);done[i]=true;left--;progress=true;
        }
        if(progress||!left)continue;
        for(int i=0;i<n;i++){
            if(done[i])continue;SsaMove *d=&moves[i];
            if(fp){if(d->dst_reg>=0)y_fmov_dd(0,d->dst_reg);else y_dmem(true,0,29,ssa_disp(d->dst_slot));}
            else if(d->dst_reg>=0)a_mov(0,d->dst_reg);else y_slot(true,0,d->dst_slot);
            for(int j=0;j<n;j++)if(!done[j]&&ssa_move_reads(&moves[j],d))moves[j].src_reg=0;
            break;
        }
    }
    free(done);
}
static void y_phi_moves(int from,int to){
    SsaBlock *t=SB(to);if(!t->phis.n)return;int index=-1;for(int p=0;p<t->preds.n;p++)if(t->preds.v[p]==from)index=p;
    if(index<0)fatal("SSA: aresta sem predecessor");
    SsaMove *moves=mem((size_t)t->phis.n*sizeof(*moves));
    for(int pass=0;pass<2;pass++){
        int n=0;
        for(int k=0;k<t->phis.n;k++){
            SsaValue *phi=SV(t->phis.v[k]);if(!ssa_needs_location(phi)||(phi->type==ST_F64)!=(pass==1))continue;
            SsaMove *m=&moves[n++];m->dst_reg=phi->reg;m->dst_slot=phi->reg>=0?-1:phi->slot;m->src=phi->args[index];m->src_reg=-1;
        }
        y_parallel(moves,n,pass==1);
    }
    free(moves);
}
/* Callee-saved registers live in the frame after the value slots, in the
 * layout of ssa_frame_bytes (a d register takes two words). */
static void y_saves(bool restore){
    int index=S->slots;
    for(int r=0;r<ssa_ncallee;r++)if(S->saved&(1u<<r)){y_slot(restore,ssa_callee_regs[r],index);index++;}
    for(int r=8;r<16;r++)if(S->xsaved&(1u<<r)){y_dmem(restore,r,29,ssa_disp(index+1));index+=2;}
}
static void y_epilogue(void){y_saves(true);a_mov(31,29);a_ins(0xa8c17bfd);a_ins(0xd65f03c0);}
static void y_condition_branch(SsaBlock *b,int next){
    SsaValue *c=SV(b->cond);int cc;
    if(c->fused)cc=y_compare(c);
    else{a_test(y_reg_of(b->cond,0));cc=1;}
    int yes=b->succ[0],no=b->succ[1];
    if(yes==next)y_bcond(cc^1,SB(no)->label);
    else{y_bcond(cc,SB(yes)->label);if(no!=next)a_branch(SB(no)->label);}
}
/* ---- values ---- */
static void y_binary(int id){
    SsaValue *v=SV(id);int op=v->op;uint64_t k=0;bool constant=ssa_is_const(v->b,&k);
    if(ssa_compare(op)){if(!ssa_needs_location(v))return;int cc=y_compare(v);int w=v->reg>=0?v->reg:0;y_cset(w,cc);y_put(id,w);return;}
    if(v->type==ST_F64){
        if(!ssa_needs_location(v))return;
        int w=v->reg>=0?v->reg:0,l=y_dreg_of(v->a,0),r=y_dreg_of(v->b,1);
        uint32_t ins=op=='+'?0x1e602800u:op=='-'?0x1e603800u:op=='*'?0x1e600800u:0x1e601800u;
        a_ins(ins|((unsigned)r<<16)|((unsigned)l<<5)|(unsigned)w);y_dput(id,w);return;
    }
    if(op=='/'||op=='%'){
        bool uns=ssa_unsigned(v->ty);int rb=y_reg_of(v->b,1);
        if(!constant||!k)y_cbz(rb,y_trap(op=='/'?2:8,v->site));
        if(!ssa_needs_location(v))return;
        int ra=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;
        uint32_t div=uns?0x9ac00800u:0x9ac00c00u;
        if(op=='/')a_rr(div,w,ra,rb);
        else{a_rr(div,2,ra,rb);a_ins(0x9b008000u|((unsigned)rb<<16)|((unsigned)ra<<10)|(2u<<5)|(unsigned)w);}
        y_norm(v->ty,w);y_put(id,w);return;
    }
    if(op==T_SHL||op==T_SHR){
        bool uns=ssa_unsigned(v->ty);uint64_t limit=(uint64_t)ssa_shift_limit(v->ty);
        if(constant&&k<=limit){
            if(!ssa_needs_location(v))return;int ra=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;unsigned s=(unsigned)k;
            if(!s)a_mov(w,ra);
            else if(op==T_SHL)a_ins(0xd3400000u|(((64-s)&63)<<16)|((63-s)<<10)|((unsigned)ra<<5)|(unsigned)w);
            else a_ins((uns?0xd340fc00u:0x9340fc00u)|(s<<16)|((unsigned)ra<<5)|(unsigned)w);
            y_norm(v->ty,w);y_put(id,w);return;
        }
        int rb=y_reg_of(v->b,1);a_ins(0xf100001fu|((unsigned)limit<<10)|((unsigned)rb<<5));y_bcond(8,y_trap(3,v->site));
        if(!ssa_needs_location(v))return;
        int ra=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;
        a_rr(op==T_SHL?0x9ac02000u:uns?0x9ac02400u:0x9ac02800u,w,ra,rb);y_norm(v->ty,w);y_put(id,w);return;
    }
    if(!ssa_needs_location(v))return;
    int ra=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;
    if((op=='+'||op=='-')&&constant&&(k<4096||-k<4096)){
        bool add=(op=='+')==(k<4096);uint64_t m=k<4096?k:-k;
        a_ins((add?0x91000000u:0xd1000000u)|((unsigned)m<<10)|((unsigned)ra<<5)|(unsigned)w);
    }else{
        int rb=y_reg_of(v->b,1);
        switch(op){
        case '+':a_rr(0x8b000000u,w,ra,rb);break;case '-':a_rr(0xcb000000u,w,ra,rb);break;
        case '*':a_rr(0x9b007c00u,w,ra,rb);break;case '&':a_rr(0x8a000000u,w,ra,rb);break;
        case '|':a_rr(0xaa000000u,w,ra,rb);break;case '^':a_rr(0xca000000u,w,ra,rb);break;
        default:fatal("SSA ARM64: operação inválida");
        }
    }
    y_norm(v->ty,w);y_put(id,w);
}
static void y_call(int id){
    SsaValue *v=SV(id);Function *callee=v->callee;int n=v->nargs;
    if(!v->mode&&callee->ssa){
        SsaMove *moves=mem((size_t)(n?n:1)*sizeof(*moves));int m=0;
        for(int i=0;i<n;i++)if(SV(v->args[i])->type!=ST_F64){moves[m].dst_reg=ssa_arg_regs[i];moves[m].dst_slot=-1;moves[m].src=v->args[i];moves[m].src_reg=-1;m++;}
        y_parallel(moves,m,false);free(moves);
        for(int i=0;i<n;i++)if(SV(v->args[i])->type==ST_F64)y_get(ssa_arg_regs[i],v->args[i]);
        a_call(callee->ssa_label);
    }else{
        for(int i=0;i<n;i++){y_get(0,v->args[i]);a_push(0);}
        if(v->mode){
            a_mem(true,0,31,(n-1)*16,8);a_mem(true,0,0,0,8);a_add(2,0,(int64_t)v->op*8);a_mem(true,0,2,0,8);a_rr(0x8b000000u,0,0,2);a_ins(0xd63f0000);
        }else a_call(callee->label);
        a_clean(n);
    }
    if(v->type!=ST_VOID)y_put(id,0);
}
static void y_print(SsaValue *v){
    int n=v->nargs;for(int i=0;i<n;i++){y_get(0,v->args[i]);a_push(0);}
    for(int i=0;i<n;i++){
        if(i&&v->op!=T_WRITE){a_imm(0,32);a_imm(1,1);a_rt(RT_print_char);}
        int type=SV(v->args[i])->type;Type t=v->tys[i];a_mem(true,0,31,(n-1-i)*16,8);a_imm(1,1);
        a_rt(type==ST_STR?RT_print_str:type==ST_F64?RT_print_float:type==ST_BOOL?RT_print_bool:type==ST_REF?RT_print_ptr:ssa_unsigned(t)?RT_print_uint:RT_print_int);
    }
    a_clean(n);if(v->op!=T_WRITE){a_imm(0,10);a_imm(1,1);a_rt(RT_print_char);}
}
static void y_value(int id){
    SsaValue *v=SV(id);
    switch(v->kind){
    case SV_PARAM:case SV_PHI:case SV_CONST:case SV_STR:return;
    case SV_NEG:case SV_NOT:case SV_LNOT:{
        if(!ssa_needs_location(v))return;
        if(v->type==ST_F64){int w=v->reg>=0?v->reg:0,a=y_dreg_of(v->a,0);a_ins(0x1e614000u|((unsigned)a<<5)|(unsigned)w);y_dput(id,w);return;}
        int a=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;
        if(v->kind==SV_LNOT)a_ins(0xd2400000u|((unsigned)a<<5)|(unsigned)w);
        else{a_ins((v->kind==SV_NEG?0xcb0003e0u:0xaa2003e0u)|((unsigned)a<<16)|(unsigned)w);y_norm(v->ty,w);}
        y_put(id,w);return;
    }
    case SV_BIN:if(!v->fused)y_binary(id);return;
    case SV_CAST:{
        if(!ssa_needs_location(v))return;
        int fc=SV(v->a)->type,tc=v->type;
        if(v->op!=T_BOOL&&tc==ST_INT&&(fc==ST_INT||fc==ST_BOOL)){int a=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;a_mov(w,a);y_norm(v->ty,w);y_put(id,w);return;}
        if(v->op!=T_BOOL&&tc==ST_F64&&fc==ST_INT){int a=y_reg_of(v->a,0),w=v->reg>=0?v->reg:0;a_ins((v->aty.kind==TY_U64&&!v->aty.depth?0x9e630000u:0x9e620000u)|((unsigned)a<<5)|(unsigned)w);y_dput(id,w);return;}
        y_get(0,v->a);a_cast(v->aty,v->ty);y_put(id,0);return;
    }
    case SV_LOAD:{
        if(!ssa_needs_location(v))return;
        int base,index;int32_t disp;y_memory_operand(v,&base,&index,&disp);
        int skip=-1;if(v->guard){skip=new_label();y_cbz(base,skip);}
        if(v->type==ST_F64){int w=v->reg>=0?v->reg:0;y_access(false,v->ty,true,w,base,index,v->scale,disp);y_dput(id,w);}
        else{int w=v->reg>=0?v->reg:0;y_access(false,v->ty,false,w,base,index,v->scale,disp);y_put(id,w);}
        if(skip>=0)mark(skip,&code);
        return;
    }
    case SV_STORE:{
        int base,index;int32_t disp;y_memory_operand(v,&base,&index,&disp);
        int value=v->args[0];SsaValue *x=SV(value);
        if(x->type==ST_F64&&x->kind!=SV_CONST&&x->reg>=0)y_access(true,v->ty,true,x->reg,base,index,v->scale,disp);
        else{Type ty=v->ty;if(floating(ty))ty=type_i64;y_access(true,ty,false,y_reg_of(value,0),base,index,v->scale,disp);}
        return;
    }
    case SV_NULLCHK:y_cbz(y_reg_of(v->a,0),y_trap(1,v->site));return;
    case SV_BOUNDCHK:y_cmp_value(y_reg_of(v->a,0),v->b);y_bcond(2,y_trap(v->op?v->op:9,v->site));return;
    case SV_DROP:y_get(0,v->a);a_release(v->ty);return;
    case SV_ALLOC:{
        BackendValue *c=v->bv;
        a_imm(0,(uint64_t)c->layout->size);a_site(1,v->site);a_rt(RT_alloc);
        if(c->tagged){a_imm(1,(uint64_t)c->offset);a_mem(false,1,0,0,8);}
        else{
            a_address(1,c->layout->label);a_mem(false,1,0,0,8);
            for(int i=0;i<c->fields.n;i++){Field *f=c->fields.v[i];if(equal_type(f->ty,type_str)){a_address(1,string_label("",0));a_mem(false,1,0,f->offset,8);}}
        }
        y_put(id,0);return;
    }
    case SV_RTALLOC:{
        y_get(0,v->a);
        if(v->op==T_BUFFER||v->op==T_TRY_BUFFER){
            int valid=new_label(),sized=new_label();a_imm(1,(uint64_t)INT64_MAX/(unsigned)value_size(v->ty));a_cmp(0,1);y_bcond(9,valid);
            if(v->op==T_TRY_BUFFER){a_imm(0,UINT64_MAX);a_branch(sized);}else a_panic(4,v->site);
            mark(valid,&code);if(value_size(v->ty)>1){a_imm(1,(uint64_t)value_size(v->ty));a_rr(0x9b007c00u,0,0,1);}mark(sized,&code);
        }
        a_site(1,v->site);a_rt(v->op==T_TRY_BUFFER?RT_try_alloc:RT_alloc);y_put(id,0);return;
    }
    case SV_CALL:y_call(id);return;
    case SV_PRINT:y_print(v);return;
    default:fatal("SSA ARM64: opcode inválido");
    }
}
static void ssa_emit_arm64(Function *f){
    S=f->ssa;y_ntraps=0;
    unsigned bytes=ssa_frame_bytes();
    /* Stack ABI entry: arguments pushed left to right, 16 bytes each. */
    for(int i=0;i<S->nparams;i++)a_mem(true,ssa_arg_regs[i],31,16*(S->nparams-1-i),8);
    mark(f->ssa_label,&code);
    a_ins(0xa9bf7bfd);a_mov(29,31);
    a_mov(0,31);a_add(0,0,-(int64_t)bytes);a_mem(true,1,27,104,8);a_cmp(0,1);y_bcond(3,y_trap(11,f->t));
    if(bytes)a_add(31,31,-(int64_t)bytes);
    y_saves(false);
    /* f64 parameters first (their argument registers may be overwritten by
     * the integer moves), then the integer parallel move. */
    for(int i=0;i<S->nparams;i++){
        SsaValue *p=SV(S->params[i]);if(!ssa_needs_location(p)||p->type!=ST_F64)continue;
        if(p->reg>=0)y_fmov_dx(p->reg,ssa_arg_regs[i]);else y_slot(false,ssa_arg_regs[i],p->slot);
    }
    SsaMove moves[6];int n=0;
    for(int i=0;i<S->nparams;i++){
        SsaValue *p=SV(S->params[i]);if(!ssa_needs_location(p)||p->type==ST_F64)continue;
        moves[n].dst_reg=p->reg;moves[n].dst_slot=p->reg>=0?-1:p->slot;moves[n].src=S->params[i];moves[n].src_reg=ssa_arg_regs[i];n++;
    }
    y_parallel(moves,n,false);
    for(int j=0;j<S->order.n;j++)SB(S->order.v[j])->label=new_label();
    for(int j=0;j<S->order.n;j++){
        int id=S->order.v[j];SsaBlock *b=SB(id);int next=j+1<S->order.n?S->order.v[j+1]:-1;
        mark(b->label,&code);
        for(int k=0;k<b->insts.n;k++)y_value(b->insts.v[k]);
        switch(b->term){
        case SJ_JUMP:{
            int target=b->succ[0];y_phi_moves(id,target);
            SsaBlock *t=SB(target);
            if(target!=next&&ssa_rotatable(t)&&ssa_order_index(target)<=j){y_condition_branch(t,next);break;}
            if(target!=next)a_branch(t->label);break;
        }
        case SJ_BRANCH:y_condition_branch(b,next);break;
        case SJ_RET:if(b->ret>=0)y_get(0,b->ret);else a_imm(0,0);y_epilogue();break;
        case SJ_TRAP:a_panic(b->reason,b->site);break;
        default:fatal("SSA: bloco sem terminador");
        }
    }
    for(int i=0;i<y_ntraps;i++){mark(y_traps[i].label,&code);a_panic(y_traps[i].reason,y_traps[i].site);}
    y_ntraps=0;S=NULL;
}
