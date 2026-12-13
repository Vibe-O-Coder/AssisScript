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
    for(int i=0;i<S->values.n;i++){
        SsaValue *v=SV(i);if(v->dead||v->replaced>=0||(v->block>=0&&!SB(v->block)->reachable))continue;
        if(v->kind==SV_ADDR&&v->type!=ST_REF&&v->type!=ST_STR)return false;   /* c_callback as an integer */
        switch(v->kind){
        case SV_CONST:case SV_PARAM:case SV_PHI:case SV_BIN:case SV_NEG:case SV_NOT:case SV_LNOT:case SV_STR:
        case SV_CAST:case SV_LOAD:case SV_STORE:case SV_NULLCHK:case SV_BOUNDCHK:case SV_DROP:case SV_ALLOC:case SV_RTALLOC:
        case SV_ADDR:case SV_PTRADD:case SV_PART:case SV_BITS:case SV_STRLEN:case SV_STREQ:case SV_ISA:case SV_FRAME:break;
        case SV_RT:
            switch(v->op){
            case T_NOW:case T_CIVIL:case T_ARGC:case T_IO_ERROR:case T_SLEEP:case T_FILE_REMOVE:case T_FILE_SYNC:case T_ARG_LEN:case T_FILE_CLOSE:
            case T_FILE_OPEN:case T_FILE_REPLACE:case T_FILE_READ:case T_FILE_WRITE:case T_ARG_COPY:case T_WRITE_BYTES:case T_GROW:case T_READ:break;
            default:return false;
            }
            if(v->nargs>4)return false;
            break;
        case SV_CALL:
            if(v->mode<SC_DIRECT||v->mode>SC_INDIRECT)return false;
            if((v->mode==SC_DIRECT||v->mode==SC_VIRTUAL)&&!v->callee)return false;
            if(v->scale>8&&!(v->flat&&(v->mode||!v->callee->ssa)))return false;   /* register results: x0-x3, x10-x13 */
            if(v->mode==SC_DIRECT&&v->callee->ssa&&v->nargs>6)return false;
            break;
        case SV_PRINT:for(int a=0;a<v->nargs;a++){int t=SV(v->args[a])->type;if(t!=ST_STR&&t!=ST_F64&&t!=ST_BOOL&&t!=ST_REF&&t!=ST_INT)return false;}break;
        default:return false;   /* kinds added later for x86_64 only */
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
static Function *y_fn;
static void y_site(int reg,Token *t){a_site(reg,t?t:y_fn->t);}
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
    int size=ssa_f64(ty)?8:value_size(ty);uint32_t op;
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
    if(ssa_f32(v->aty)){if(!ssa_needs_location(v))return;y_get(0,v->a);y_get(1,v->b);a_operation(op,v->aty,v->aty,v->site);y_put(id,0);return;}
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
/* Registers of the scalars of an aggregate result (register ABI): x0-x3 are
 * scratch, x10-x13 only hold values that no return or call keeps alive. */
static const int y_ret_regs[8]={0,1,2,3,10,11,12,13};
static int y_last_call=-1;
static int y_round16(int size){return (size+15)&~15;}
/* After a register ABI call: the result scalars to their parts. Up to four
 * come in scratch registers; with more, every source is saved first (a part
 * may live in x10-x13). */
static void y_take_results(int id,int n){
    if(n<=4){for(int k=0;k<n;k++){int part=id+1+k;if(ssa_needs_location(SV(part)))y_put(part,y_ret_regs[k]);}return;}
    for(int k=0;k<n;k++)a_push(y_ret_regs[k]);
    for(int k=n-1;k>=0;k--){a_pop(0);int part=id+1+k;if(ssa_needs_location(SV(part)))y_put(part,0);}
}
/* Return: scalar 0 in x0, the others of an aggregate in y_ret_regs. */
static void y_return(SsaBlock *b){
    int n=0;while(n<7&&b->xret[n]>=0)n++;
    if(n==0){if(b->ret>=0)y_get(0,b->ret);else a_imm(0,0);return;}
    if(n<4){y_get(0,b->ret);for(int k=0;k<n;k++)y_get(y_ret_regs[k+1],b->xret[k]);return;}
    y_get(0,b->ret);a_push(0);for(int k=0;k<n;k++){y_get(0,b->xret[k]);a_push(0);}
    for(int k=n;k>=0;k--)a_pop(y_ret_regs[k]);
}
/* The call of a stack ABI call: by label, through the vtable of the receiver
 * (deepest argument; slot 0 for a closure) or through a function pointer. */
static void y_call_target(int mode,int slot,int n,Function *callee){
    if(mode==SC_INDIRECT){a_mem(true,0,31,(n-1)*16,8);a_ins(0xd63f0000);}
    else if(mode){a_mem(true,0,31,(n-1)*16,8);a_mem(true,0,0,0,8);a_add(2,0,(int64_t)slot*8);a_mem(true,0,2,0,8);a_rr(0x8b000000u,0,0,2);a_ins(0xd63f0000);}
    else a_call(callee->label);
}
/* A flat call through the stack ABI (accumulator callee, vtable): each
 * aggregate goes in a temporary above the arguments, passed by address, and
 * an aggregate result comes back through a hidden pointer pushed first. */
static void y_flat_stack_call(SsaValue *v,int id){
    Function *callee=v->callee;int receiver=callee?(callee->owner?1:0):1,nlog=callee?callee->params.n+receiver:(int)v->imm;
    int *temp=mem((size_t)(nlog?nlog:1)*sizeof(int)),total=0,result_at=-1;
    for(int i=0;i<nlog;i++){
        temp[i]=-1;if(i<receiver)continue;Type t=ssa_flat_param(v,i,receiver);
        if(ssa_agg(t)){temp[i]=total;total+=ssa_round8(value_size(t));}
    }
    bool agg_result=callee&&ssa_agg(callee->result);if(agg_result){result_at=total;total+=ssa_round8(value_size(callee->result));}
    total=y_round16(total);
    if(total)a_add(31,31,-(int64_t)total);
    for(int i=0,at=0;i<nlog;i++){
        if(temp[i]<0){at++;continue;}
        Type t=ssa_flat_param(v,i,receiver);SsaLayout L;ssa_layout(t,&L);int size=ssa_round8(value_size(t));
        a_add(3,31,temp[i]);
        for(int o=0;o<size;o+=8)a_mem(false,31,3,o,8);
        for(int k=0;k<L.n;k++,at++){
            int x=v->args[at];
            if(SV(x)->type==ST_F64){int d=y_dreg_of(x,0);y_access(true,L.ty[k],true,d,3,-1,1,L.offset[k]);}
            else y_access(true,L.ty[k],false,y_reg_of(x,0),3,-1,1,L.offset[k]);
        }
    }
    int pushed=0;
    if(agg_result){a_add(0,31,result_at);a_push(0);pushed++;}
    for(int i=0,at=0;i<nlog;i++){
        if(temp[i]<0){y_get(0,v->args[at++]);a_push(0);pushed++;continue;}
        SsaLayout L;ssa_layout(ssa_flat_param(v,i,receiver),&L);at+=L.n;
        a_add(0,31,temp[i]+16*pushed);a_push(0);pushed++;
    }
    y_call_target(v->mode,v->op,nlog,callee);
    a_clean(pushed);
    if(agg_result){
        /* x0 = the hidden pointer: each scalar straight to its part. */
        SsaLayout R;ssa_layout(callee->result,&R);a_mov(3,0);
        for(int k=0;k<R.n;k++){
            int part=id+1+k;if(!ssa_needs_location(SV(part)))continue;
            if(SV(part)->type==ST_F64){int w=SV(part)->reg>=0?SV(part)->reg:0;y_access(false,R.ty[k],true,w,3,-1,1,R.offset[k]);y_dput(part,w);}
            else{y_access(false,R.ty[k],false,0,3,-1,1,R.offset[k]);y_put(part,0);}
        }
    }
    if(total)a_add(31,31,total);
    free(temp);
}
static void y_call(int id){
    SsaValue *v=SV(id);Function *callee=v->callee;int n=v->nargs;
    if(v->flat&&(v->mode||!callee->ssa)){y_flat_stack_call(v,id);if(v->type!=ST_VOID)y_put(id,0);return;}
    if(v->mode==SC_DIRECT&&callee->ssa){
        SsaMove *moves=mem((size_t)(n?n:1)*sizeof(*moves));int m=0;
        for(int i=0;i<n;i++)if(SV(v->args[i])->type!=ST_F64){moves[m].dst_reg=ssa_arg_regs[i];moves[m].dst_slot=-1;moves[m].src=v->args[i];moves[m].src_reg=-1;m++;}
        y_parallel(moves,m,false);free(moves);
        for(int i=0;i<n;i++)if(SV(v->args[i])->type==ST_F64)y_get(ssa_arg_regs[i],v->args[i]);
        a_call(callee->ssa_label);
    }else{
        for(int i=0;i<n;i++){y_get(0,v->args[i]);a_push(0);}
        y_call_target(v->mode,v->op,n,callee);
        a_clean(n);
    }
    if(v->scale){y_take_results(id,v->scale);return;}
    if(v->type!=ST_VOID)y_put(id,0);
}
/* Stack ABI entry of a flat function: an aggregate argument is the address
 * of the caller's copy; an aggregate result goes through the hidden pointer
 * pushed before the arguments, which is also returned in x0. */
static void y_flat_entry(Function *f){
    int receiver=f->owner?1:0,nlog=f->params.n+receiver,at=0;
    for(int i=0;i<nlog;i++){
        int off=16*(nlog-1-i);Type t=i<receiver?type_i64:((Var*)f->params.v[i-receiver])->ty;
        if(i<receiver||!ssa_agg(t)){a_mem(true,ssa_arg_regs[at++],31,off,8);continue;}
        SsaLayout L;ssa_layout(t,&L);a_mem(true,0,31,off,8);
        for(int k=0;k<L.n;k++)y_access(false,ssa_bits_type(L.ty[k]),false,ssa_arg_regs[at++],0,-1,1,L.offset[k]);
    }
    if(!ssa_agg(f->result))return;
    SsaLayout R;ssa_layout(f->result,&R);int size=ssa_round8(value_size(f->result));
    a_ins(0xa9bf7bfd);a_mov(29,31);a_call(f->ssa_label);
    a_mem(true,15,29,16+16*nlog,8);
    for(int o=0;o<size;o+=8)a_mem(false,31,15,o,8);
    for(int k=0;k<R.n;k++)y_access(true,ssa_bits_type(R.ty[k]),false,y_ret_regs[k],15,-1,1,R.offset[k]);
    a_mov(0,15);a_mov(31,29);a_ins(0xa8c17bfd);a_ins(0xd65f03c0);
}
static void y_print(SsaValue *v){
    int n=v->nargs,count=v->flat?(int)v->imm:n,fd=v->mode?v->mode:1;for(int i=0;i<n;i++){y_get(0,v->args[i]);a_push(0);}
    for(int i=0,at=0;i<count;i++){
        if(i&&v->op!=T_WRITE){a_imm(0,32);a_imm(1,(uint64_t)fd);a_rt(RT_print_char);}
        Type t=v->tys[i];
        if(slice_type(t)){a_mem(true,1,31,(n-1-at)*16,8);a_mem(true,2,31,(n-2-at)*16,8);a_imm(0,(uint64_t)fd);a_rt(RT_write);at+=2;continue;}
        int type=SV(v->args[at])->type;a_mem(true,0,31,(n-1-at)*16,8);at++;
        if(ssa_f32(t)){a_cast(t,(Type){TY_F64,0,NULL,NULL});a_imm(1,(uint64_t)fd);a_rt(RT_print_float);continue;}
        a_imm(1,(uint64_t)fd);
        a_rt(type==ST_STR?RT_print_str:type==ST_F64?RT_print_float:type==ST_BOOL?RT_print_bool:type==ST_REF?RT_print_ptr:ssa_unsigned(t)?RT_print_uint:RT_print_int);
    }
    a_clean(n);if(v->op!=T_WRITE){a_imm(0,10);a_imm(1,(uint64_t)fd);a_rt(RT_print_char);}
}
/* Runtime intrinsics: arguments in x0-x3 as arm64_emit.h's a_runtime leaves
 * them (a slice's count in x3, checked before the call replaces x3 with the
 * runtime state). */
static void y_runtime(int id){
    SsaValue *v=SV(id);int n=v->nargs;
    for(int i=0;i<n;i++){y_get(0,v->args[i]);a_push(0);}
    for(int i=n-1;i>=0;i--)a_pop(i);
    size_t rt;
    switch(v->op){
    case T_NOW:rt=RT_now;break;case T_CIVIL:rt=RT_civil;break;case T_ARGC:rt=RT_argc;break;case T_IO_ERROR:rt=RT_io_error;break;
    case T_SLEEP:rt=RT_sleep;break;case T_FILE_REMOVE:rt=RT_file_remove;break;case T_FILE_SYNC:rt=RT_file_sync;break;
    case T_ARG_LEN:rt=RT_arg_len;break;case T_FILE_CLOSE:rt=RT_file_close;break;case T_FILE_OPEN:rt=RT_file_open;break;case T_FILE_REPLACE:rt=RT_file_replace;break;
    case T_FILE_READ:case T_FILE_WRITE:case T_ARG_COPY:case T_WRITE_BYTES:
        if(v->mode==BM_SLICE){a_cmp(2,3);y_bcond(8,y_trap(4,v->site));}
        else if(v->mode==BM_BUFFER){a_mem(true,3,1,-16,8);a_cmp(2,3);y_bcond(8,y_trap(4,v->site));}
        rt=v->op==T_FILE_READ?RT_file_read:v->op==T_FILE_WRITE?RT_file_write:v->op==T_WRITE_BYTES?RT_stdout_write:RT_arg_copy;break;
    case T_GROW:{
        int size=value_size(v->aty);a_imm(2,(uint64_t)INT64_MAX/(unsigned)size);a_cmp(1,2);y_bcond(8,y_trap(4,v->site));
        if(size>1){a_imm(2,(uint64_t)size);a_rr(0x9b007c00u,1,1,2);}
        y_site(2,v->site);rt=RT_realloc;break;
    }
    case T_READ:
        if(v->mode==BM_BUFFER){a_mem(true,3,0,-16,8);a_cmp(1,3);y_bcond(8,y_trap(4,v->site));}
        y_site(2,v->site);rt=RT_read;break;
    default:fatal("SSA ARM64: intrínseco inválido");return;
    }
    a_rt(rt);
    if(v->type!=ST_VOID)y_put(id,0);
}
static void y_value(int id){
    SsaValue *v=SV(id);
    if(v->kind!=SV_PART)y_last_call=v->kind==SV_CALL?id:-1;
    switch(v->kind){
    case SV_PARAM:case SV_PHI:case SV_CONST:case SV_STR:return;
    case SV_ADDR:{
        if(!ssa_needs_location(v))return;int w=v->reg>=0?v->reg:0;
        a_address(w,v->callee?(v->op?v->callee->callback_label:v->callee->label):string_label(v->text,v->length));y_put(id,w);return;
    }
    case SV_PTRADD:{
        if(!ssa_needs_location(v))return;
        int base=y_reg_of(v->a,1),w=v->reg>=0?v->reg:0;uint64_t k;
        if(ssa_is_const(v->b,&k)){int64_t d=(int64_t)k*v->scale;if(d>-4096&&d<4096)a_add(w,base,d);else{a_imm(2,(uint64_t)d);a_rr(0x8b000000u,w,base,2);}}
        else{
            int index=y_reg_of(v->b,2),sh=ssa_log2(v->scale);
            if(sh>=0)a_ins(0x8b000000u|((unsigned)sh<<10)|((unsigned)index<<16)|((unsigned)base<<5)|(unsigned)w);
            else{a_imm(3,(uint64_t)v->scale);a_ins(0x9b000000u|(3u<<16)|((unsigned)base<<10)|((unsigned)index<<5)|(unsigned)w);}
        }
        y_put(id,w);return;
    }
    case SV_BITS:{
        if(!ssa_needs_location(v))return;
        if(v->type==ST_F64){int w=v->reg>=0?v->reg:0;y_get(1,v->a);y_fmov_dx(w,1);y_dput(id,w);return;}
        int w=v->reg>=0?v->reg:0;y_get(w,v->a);y_put(id,w);return;
    }
    case SV_PART:if(y_last_call!=v->op)fatal("SSA: parte de resultado longe da chamada");return;   /* written by its call */
    case SV_RT:y_runtime(id);return;
    case SV_FRAME:{if(!ssa_needs_location(v))return;int w=v->reg>=0?v->reg:0;a_add(w,29,ssa_disp((int)v->imm));y_put(id,w);return;}
    case SV_ISA:{
        if(!ssa_needs_location(v))return;
        Vec *m=&v->bv->matches;int yes=new_label(),no=new_label(),done=new_label();
        y_get(2,v->a);y_cbz(2,no);a_mem(true,3,2,0,8);
        for(int i=0;i<m->n;i++){a_address(1,((Class*)m->v[i])->label);a_cmp(1,3);y_bcond(0,yes);}
        mark(no,&code);a_imm(0,0);a_branch(done);
        mark(yes,&code);if(v->type==ST_BOOL)a_imm(0,1);else a_mov(0,2);
        mark(done,&code);y_put(id,0);return;
    }
    case SV_STRLEN:{
        if(!ssa_needs_location(v))return;
        int done=new_label(),loop=new_label();y_get(1,v->a);a_imm(0,0);y_cbz(1,done);
        mark(loop,&code);a_ins(0x38606822u);y_cbz(2,done);a_add(0,0,1);a_branch(loop);   /* ldrb w2,[x1,x0] */
        mark(done,&code);y_put(id,0);return;
    }
    case SV_STREQ:{
        if(!ssa_needs_location(v))return;
        int yes=new_label(),no=new_label(),loop=new_label(),done=new_label();
        y_get(1,v->a);y_get(2,v->b);
        a_cmp(1,2);y_bcond(0,yes);y_cbz(1,no);y_cbz(2,no);
        mark(loop,&code);a_ins(0x38401420u);a_ins(0x38401443u);a_cmp(0,3);y_bcond(1,no);y_cbz(0,yes);a_branch(loop);   /* ldrb w0,[x1],#1; ldrb w3,[x2],#1 */
        mark(yes,&code);a_imm(0,v->op==T_EQ?1:0);a_branch(done);
        mark(no,&code);a_imm(0,v->op==T_EQ?0:1);
        mark(done,&code);y_put(id,0);return;
    }
    case SV_NEG:case SV_NOT:case SV_LNOT:{
        if(!ssa_needs_location(v))return;
        if(ssa_f32(v->ty)){y_get(0,v->a);a_unary('-',v->ty);y_put(id,0);return;}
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
        if(ssa_f32(v->ty)||ssa_f32(v->aty)){y_get(0,v->a);a_cast(v->aty,v->ty);y_put(id,0);return;}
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
        else{Type ty=v->ty;if(ssa_f64(ty))ty=type_i64;y_access(true,ty,false,y_reg_of(value,0),base,index,v->scale,disp);}
        return;
    }
    case SV_NULLCHK:y_cbz(y_reg_of(v->a,0),y_trap(1,v->site));return;
    case SV_BOUNDCHK:y_cmp_value(y_reg_of(v->a,0),v->b);y_bcond(2,y_trap(v->op?v->op:9,v->site));return;
    case SV_DROP:y_get(0,v->a);a_release(v->ty);return;
    case SV_ALLOC:{
        BackendValue *c=v->bv;
        a_imm(0,(uint64_t)c->layout->size);y_site(1,v->site);a_rt(v->op?RT_try_alloc:RT_alloc);
        int refused=-1;if(v->op){refused=new_label();y_cbz(0,refused);}
        if(c->tagged){a_imm(1,(uint64_t)c->offset);a_mem(false,1,0,0,8);}
        else{
            a_address(1,c->layout->label);a_mem(false,1,0,0,8);
            for(int i=0;i<c->fields.n;i++){Field *f=c->fields.v[i];if(equal_type(f->ty,type_str)){a_address(1,string_label("",0));a_mem(false,1,0,f->offset,8);}}
        }
        if(refused>=0)mark(refused,&code);
        y_put(id,0);return;
    }
    case SV_RTALLOC:{
        y_get(0,v->a);
        if(v->op==T_BUFFER||v->op==T_TRY_BUFFER){
            int valid=new_label(),sized=new_label();a_imm(1,(uint64_t)INT64_MAX/(unsigned)value_size(v->ty));a_cmp(0,1);y_bcond(9,valid);
            if(v->op==T_TRY_BUFFER){a_imm(0,UINT64_MAX);a_branch(sized);}else a_panic(4,v->site);
            mark(valid,&code);if(value_size(v->ty)>1){a_imm(1,(uint64_t)value_size(v->ty));a_rr(0x9b007c00u,0,0,1);}mark(sized,&code);
        }
        y_site(1,v->site);a_rt(v->op==T_TRY_BUFFER?RT_try_alloc:RT_alloc);y_put(id,0);return;
    }
    case SV_CALL:y_call(id);return;
    case SV_PRINT:y_print(v);return;
    default:fatal("SSA ARM64: opcode inválido");
    }
}
static void ssa_emit_arm64(Function *f){
    S=f->ssa;y_ntraps=0;y_fn=f;
    unsigned bytes=ssa_frame_bytes();
    /* Stack ABI entry: arguments pushed left to right, 16 bytes each. */
    if(S->flat)y_flat_entry(f);
    else for(int i=0;i<S->nparams;i++)a_mem(true,ssa_arg_regs[i],31,16*(S->nparams-1-i),8);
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
        case SJ_RET:y_return(b);y_epilogue();break;
        case SJ_TRAP:a_panic(b->reason,b->site?b->site:f->t);break;
        default:fatal("SSA: bloco sem terminador");
        }
    }
    for(int i=0;i<y_ntraps;i++){mark(y_traps[i].label,&code);a_panic(y_traps[i].reason,y_traps[i].site?y_traps[i].site:f->t);}
    y_ntraps=0;S=NULL;
}
