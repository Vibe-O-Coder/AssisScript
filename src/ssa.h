/* SSA backend for x86_64 (Linux, Windows and macOS x64) and ARM64.
 *
 * Built from the typed backend IR (backend_ir.h), never from the AST. A
 * function enters the SSA path only when every construct it uses is covered;
 * the builder bails out (longjmp) on anything else and the function keeps the
 * accumulator emitter of backend_emit.h. Both kinds of functions call each
 * other freely: an SSA function has two entries, the stack ABI entry used by
 * the old emitter, function pointers, vtables and the program entry, and an
 * internal register entry (arguments in RDI, RSI, R8, R9, R10, R11; `self`
 * first; f64 travels as bits) used by SSA callers.
 *
 * Values: integers of every width (i8..u64, normalized after each operation
 * like the accumulator), bool, f64 (XMM registers) and references (objects,
 * collections, pointers). Memory is explicit: loads and stores carry a base,
 * an optional scaled index, a displacement and an alias class (object field
 * at an offset, collection/buffer element, or raw pointer); null and bounds
 * checks are separate trapping values, so they can be deduplicated.
 *
 * Pipeline per function:
 *   1. construction (Braun et al. 2013) directly from backend blocks, with
 *      small callees (methods included) inlined *before* register
 *      allocation, short-circuit conditions lowered to control flow and local
 *      constant folding;
 *   2. trivial phi removal; dominator-based value numbering (pure values and
 *      checks), load forwarding inside a block and its single successors;
 *      loop-invariant code motion (pure values, object field loads such as an
 *      Array's length and data pointer, header checks) into the preheader;
 *      dead code removal and critical edge splitting;
 *   3. liveness over the emission order and linear scan allocation over
 *      RBX, R12-R14 (callee-saved) and RSI, RDI, R8-R11 (caller-saved) for
 *      integers and references, XMM2-XMM15 for f64; values live across a
 *      call only use callee-saved GPRs or a frame slot;
 *   4. emission with compare/branch fusion and loop rotation.
 *
 * Semantics kept from the accumulator emitter: modular arithmetic, the same
 * trap reasons and sites (null 1, division by zero 2/8, shift 3, missing
 * return 7, bounds 9, assert 10, stack 11), left-to-right evaluation, lazy
 * && and ||, IEEE comparisons (false on NaN). RAX, RCX, RDX, XMM0 and XMM1 are
 * scratch registers and are never allocated. R15 stays the runtime state.
 * Disabled with --no-opt, --symbols, --no-ssa and page targets. ARM64 (Linux
 * and macOS) shares construction, passes and allocation; its emitter is
 * ssa_arm64.h. */
#include <setjmp.h>
enum { SV_CONST,SV_PARAM,SV_PHI,SV_BIN,SV_NEG,SV_NOT,SV_LNOT,SV_CALL,SV_PRINT,SV_STR,
    SV_CAST,SV_LOAD,SV_STORE,SV_NULLCHK,SV_BOUNDCHK,SV_DROP,SV_ALLOC,SV_RTALLOC,
    SV_ADDR,SV_PTRADD,SV_PART,SV_BITS,SV_STRLEN,SV_STREQ,SV_RT,SV_ISA,SV_FRAME };
enum { ST_INT,ST_BOOL,ST_VOID,ST_STR,ST_F64,ST_REF };
enum { SJ_NONE,SJ_JUMP,SJ_BRANCH,SJ_RET,SJ_TRAP };
enum { SM_FIELD,SM_ELEM,SM_RAW };
/* SV_CALL.mode: direct, through the vtable slot `op`, through a closure,
 * through a function pointer (the last two have no callee). */
enum { SC_DIRECT,SC_VIRTUAL,SC_CLOSURE,SC_INDIRECT };
typedef struct {int *v,n,cap;} IntVec;
static void ipush(IntVec *x,int value){
    if(x->n==x->cap){x->cap=x->cap?x->cap*2:8;x->v=realloc(x->v,(size_t)x->cap*sizeof(int));if(!x->v)fatal("memória insuficiente");}
    x->v[x->n++]=value;
}
typedef struct {
    int kind,op,type,block,replaced,reg,slot,uses,a,b,nargs,pos,start,end,mem,scale,mode;
    int *args;uint64_t imm;Function *callee;Token *site;const char *text;size_t length;
    Type ty,aty,*tys;BackendValue *bv;
    bool fused,dead,crosses,nonnull,guard;
    bool flat;   /* SV_CALL/SV_PRINT with aggregates (slices, value structs) flattened into scalars */
} SsaValue;
typedef struct {
    IntVec insts,phis,preds,defs,incomplete_var,incomplete_phi;
    int succ[2],nsucc,term,cond,ret,label,start,end,reason,idom,rpo;Token *site;
    int xret[7];   /* scalars 1..7 of an aggregate result (ret is scalar 0), or -1 */
    bool sealed,reachable;uint64_t *live_in,*live_out;
} SsaBlock;
typedef struct {
    Function *source;Vec values,blocks;IntVec order,var_types;
    int entry,params[6],nparams,slots,result_type;unsigned saved,xsaved;bool leaf,inline_only;
    /* aggregate: takes or returns a value struct or slice (larger inline limits).
     * flat: such a function with an out-of-line body: aggregates travel as
     * their scalars in the argument registers, a result of two scalars at
     * most comes back in RAX:RDX; the stack entry loads the fields through
     * the pointers the old emitter passes and writes the result through its
     * hidden pointer. */
    bool aggregate,flat;int result_parts;
} SsaFunction;
typedef struct SsaFrame {
    struct SsaFrame *parent;Function *fn;BackendFunction *bf;Var **vars;int *index;int nvars;
    int *map,body,cont,result_var,self_var,depth;
    int *slot;   /* frame slot of each local whose address is taken (&x), or -1 */
    int result_agg;   /* first of the field variables of a value struct result, or -1 */
} SsaFrame;
static SsaFunction *S;
/* MinGW's longjmp unwinds through SEH and crashed the Windows compiler
 * on bail-outs from deep builder frames; the GCC builtins only restore the
 * registers saved at the setjmp, which is all the bail-out needs. */
#if defined(_WIN32)&&defined(__GNUC__)
static void *ssa_escape[5];
#define ssa_setjmp(b) __builtin_setjmp(b)
#define ssa_longjmp(b) __builtin_longjmp(b,1)
#else
static jmp_buf ssa_escape;
#define ssa_setjmp(b) setjmp(b)
#define ssa_longjmp(b) longjmp(b,1)
#endif
static bool ssa_disabled,ssa_inlining;
static int ssa_inline_budget;
static int ssa_bail_line,ssa_bail_kind=-1;   /* kind: unsupported BackendValue (ASSIS_SSA_WHY) */
static bool ssa_building;
static Function *ssa_current;   /* function being built (crash diagnostics) */
static void ssa_bail_at(int line){if(!ssa_building){fprintf(stderr,"SSA BAIL FORA DO BUILD ssa.h:%d\n",line);abort();}ssa_bail_line=line;ssa_longjmp(ssa_escape);}
#define ssa_bail() ssa_bail_at(__LINE__)
static SsaValue *SV(int id){return S->values.v[id];}
static SsaBlock *SB(int id){return S->blocks.v[id];}
/* ---- types ---- */
static int ssa_type_of(Type t){
    if(t.depth)return ST_REF;
    switch(t.kind){
    case TY_I64:case TY_U8:case TY_I8:case TY_I16:case TY_I32:case TY_U16:case TY_U32:case TY_U64:return ST_INT;
    case TY_F32:return ST_INT;   /* its 32 bits in a general register, as the old emitter (ssa_f32) */
    case TY_BOOL:return ST_BOOL;
    case TY_STR:return ST_STR;
    case TY_F64:return ST_F64;
    case TY_VOID:return ST_VOID;
    case TY_NULL:case TY_FN:case TY_FILE:return ST_REF;
    case TY_OBJ:if(inline_type(t))ssa_bail();return ST_REF;
    default:ssa_bail_kind=1000+t.kind;ssa_bail();return ST_VOID;
    }
}
static const Type ssa_u64={TY_U64,0,NULL,NULL};
/* f32 travels as its bits (upper half zero) in a general register: moves,
 * loads and stores are those of a u32; arithmetic, comparisons, negation
 * and conversions go through XMM0/XMM1 like the old emitter. */
static bool ssa_f32(Type t){return !t.depth&&t.kind==TY_F32;}
static bool ssa_f64(Type t){return !t.depth&&t.kind==TY_F64;}
static bool ssa_unsigned(Type t){return unsigned_integer(t)&&t.kind!=TY_U8;}
static bool ssa_narrow(Type t){return !t.depth&&(t.kind==TY_I8||t.kind==TY_I16||t.kind==TY_I32||t.kind==TY_U8||t.kind==TY_U16||t.kind==TY_U32);}
static int ssa_shift_limit(Type t){return t.depth||t.kind==TY_U8||t.kind==TY_BOOL?63:scalar_bytes(t)*8-1;}
static uint64_t ssa_norm(Type t,uint64_t x){
    if(t.depth)return x;
    switch(t.kind){
    case TY_I8:return (uint64_t)(int64_t)(int8_t)(uint8_t)x;
    case TY_I16:return (uint64_t)(int64_t)(int16_t)(uint16_t)x;
    case TY_I32:return (uint64_t)(int64_t)(int32_t)(uint32_t)x;
    case TY_U8:return x&255;case TY_U16:return x&65535;case TY_U32:return x&0xffffffffu;
    default:return x;
    }
}
static int ssa_new(int kind,int type,int block){
    if(S->values.n>=20000)ssa_bail();
    SsaValue *v=mem(sizeof(*v));v->kind=kind;v->type=type;v->block=block;v->replaced=-1;v->reg=-1;v->slot=-1;v->a=v->b=-1;v->ty=type_i64;v->aty=type_i64;
    int id=S->values.n;push(&S->values,v);
    if(block>=0)ipush(kind==SV_PHI?&SB(block)->phis:&SB(block)->insts,id);
    return id;
}
static int ssa_const(int type,uint64_t bits){int v=ssa_new(SV_CONST,type,-1);SV(v)->imm=type==ST_BOOL?!!bits:bits;return v;}
static bool ssa_is_const(int v,uint64_t *bits){if(SV(v)->kind!=SV_CONST)return false;if(bits)*bits=SV(v)->imm;return true;}
static int ssa_block(void){
    if(S->blocks.n>=8000)ssa_bail();
    SsaBlock *b=mem(sizeof(*b));b->cond=b->ret=-1;for(int q=0;q<7;q++)b->xret[q]=-1;b->label=-1;b->reason=7;b->idom=-1;b->rpo=-1;push(&S->blocks,b);return S->blocks.n-1;
}
static void ssa_start(int b){ipush(&S->order,b);}
static void ssa_edge(int from,int to){SsaBlock *b=SB(from);if(b->nsucc>=2)fatal("SSA: bloco com mais de dois sucessores");b->succ[b->nsucc++]=to;ipush(&SB(to)->preds,from);}
static void ssa_jump(int from,int to){SB(from)->term=SJ_JUMP;ssa_edge(from,to);}
static int ssa_new_var(int type){ipush(&S->var_types,type);return S->var_types.n-1;}
/* ---- Braun et al.: variables are read and written per block ---- */
static void ssa_write(int var,int block,int value){IntVec *d=&SB(block)->defs;while(d->n<=var)ipush(d,-1);d->v[var]=value;}
static int ssa_read(int var,int block);
static void ssa_phi_operands(int var,int phi){
    SsaBlock *b=SB(SV(phi)->block);int n=b->preds.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
    for(int i=0;i<n;i++)args[i]=ssa_read(var,b->preds.v[i]);
    SV(phi)->args=args;SV(phi)->nargs=n;
}
static int ssa_read_recursive(int var,int block){
    SsaBlock *b=SB(block);int v;int type=S->var_types.v[var];
    if(!b->sealed){v=ssa_new(SV_PHI,type,block);ipush(&b->incomplete_var,var);ipush(&b->incomplete_phi,v);}
    else if(!b->preds.n)v=ssa_const(type,0);
    else if(b->preds.n==1)v=ssa_read(var,b->preds.v[0]);
    else{v=ssa_new(SV_PHI,type,block);ssa_write(var,block,v);ssa_phi_operands(var,v);}
    ssa_write(var,block,v);return v;
}
static int ssa_read(int var,int block){IntVec *d=&SB(block)->defs;if(var<d->n&&d->v[var]>=0)return d->v[var];return ssa_read_recursive(var,block);}
static int ssa_var(SsaFrame *F,Var *local){
    for(int i=0;i<F->nvars;i++)if(F->vars[i]==local){
        if(local->address_taken)ssa_bail();
        if(F->index[i]<0)F->index[i]=ssa_new_var(ssa_type_of(local->ty));
        return F->index[i];
    }
    ssa_bail();return -1;
}
/* ---- construction of values ---- */
static bool ssa_compare(int op){return op==T_EQ||op==T_NE||op=='<'||op==T_LE||op=='>'||op==T_GE;}
static bool ssa_fold(int op,Type t,uint64_t a,uint64_t b,uint64_t *out){
    int64_t sa=(int64_t)a,sb=(int64_t)b;bool u=ssa_unsigned(t);uint64_t limit=(uint64_t)ssa_shift_limit(t);
    switch(op){
    case '+':*out=a+b;break;case '-':*out=a-b;break;case '*':*out=a*b;break;
    case '&':*out=a&b;break;case '|':*out=a|b;break;case '^':*out=a^b;break;
    case '/':if(!b)return false;*out=u?a/b:sb==-1?0-a:(uint64_t)(sa/sb);break;
    case '%':if(!b)return false;*out=u?a%b:sb==-1?0:(uint64_t)(sa%sb);break;
    case T_SHL:if(b>limit)return false;*out=a<<b;break;
    case T_SHR:if(b>limit)return false;*out=u?a>>b:(uint64_t)(sa<0?~(~sa>>b):sa>>b);break;
    case T_EQ:*out=a==b;return true;case T_NE:*out=a!=b;return true;
    case '<':*out=u?a<b:sa<sb;return true;case T_LE:*out=u?a<=b:sa<=sb;return true;
    case '>':*out=u?a>b:sa>sb;return true;case T_GE:*out=u?a>=b:sa>=sb;return true;
    default:return false;
    }
    *out=ssa_norm(t,*out);return true;
}
static void ssa_check_binary(int op,int type,int a,int b){
    int ta=SV(a)->type,tb=SV(b)->type;
    if(ta!=tb||ta==ST_STR||ta==ST_VOID)ssa_bail();
    if(ssa_compare(op)){if(type!=ST_BOOL||((ta==ST_BOOL||ta==ST_REF)&&op!=T_EQ&&op!=T_NE))ssa_bail();}
    else if(type!=ta||ta==ST_REF||(ta==ST_BOOL&&op!='&'&&op!='|'&&op!='^')||(ta==ST_F64&&op!='+'&&op!='-'&&op!='*'&&op!='/'))ssa_bail();
}
/* ty: result type; aty: operand type (decides signedness and widths). */
static int ssa_binary(int op,Type ty,Type aty,int a,int b,Token *site,int block){
    int type=ssa_type_of(ty);
    if(ssa_f32(aty)||ssa_f32(ty)){
        bool cmp=ssa_compare(op);
        if(!ssa_f32(aty)||SV(a)->type!=ST_INT||SV(b)->type!=ST_INT||(cmp?type!=ST_BOOL:(!ssa_f32(ty)||(op!='+'&&op!='-'&&op!='*'&&op!='/'))))ssa_bail();
        int v=ssa_new(SV_BIN,type,block);SsaValue *n=SV(v);n->op=op;n->a=a;n->b=b;n->site=site;n->ty=ty;n->aty=aty;return v;
    }
    ssa_check_binary(op,type,a,b);
    uint64_t x=0,y=0,folded;bool ca=ssa_is_const(a,&x),cb=ssa_is_const(b,&y);bool ints=SV(a)->type==ST_INT||SV(a)->type==ST_BOOL;
    if(ints&&ca&&cb&&ssa_fold(op,ssa_compare(op)?aty:ty,x,y,&folded))return ssa_const(type,folded);
    if(cb&&type==ST_INT){
        if(y==0&&(op=='+'||op=='-'||op=='|'||op=='^'||op==T_SHL||op==T_SHR))return a;
        if(y==1&&(op=='*'||op=='/'))return a;
        if(y==0&&(op=='*'||op=='&'))return b;
    }
    if(ca&&type==ST_INT){if(x==0&&(op=='+'||op=='|'||op=='^'))return b;if(x==1&&op=='*')return b;}
    int v=ssa_new(SV_BIN,type,block);SsaValue *n=SV(v);n->op=op;n->a=a;n->b=b;n->site=site;n->ty=ty;n->aty=aty;return v;
}
static int ssa_unary(int kind,Type ty,int a,int block){
    uint64_t x;int type=ssa_type_of(ty);
    if(ssa_f32(ty)){
        if(kind!=SV_NEG)ssa_bail();
        if(ssa_is_const(a,&x))return ssa_const(type,(x^0x80000000u)&0xffffffffu);
    }else if(type==ST_F64){
        if(kind!=SV_NEG)ssa_bail();
        if(ssa_is_const(a,&x))return ssa_const(type,x^UINT64_C(0x8000000000000000));
    }else if(ssa_is_const(a,&x))return ssa_const(type,kind==SV_LNOT?!x:ssa_norm(ty,kind==SV_NEG?0-x:~x));
    int v=ssa_new(kind,type,block);SV(v)->a=a;SV(v)->ty=ty;return v;
}
static int ssa_unary_op(int op,Type ty,int a,int block){
    int type=ssa_type_of(ty);if(SV(a)->type!=type)ssa_bail();
    if(op=='+'&&(type==ST_INT||type==ST_F64))return a;
    if(op=='-'&&(type==ST_INT||type==ST_F64))return ssa_unary(SV_NEG,ty,a,block);
    if(op=='~'&&type==ST_INT)return ssa_unary(SV_NOT,ty,a,block);
    if(op=='!'&&type==ST_BOOL)return ssa_unary(SV_LNOT,ty,a,block);
    ssa_bail();return -1;
}
static void ssa_branch(int block,int cond,int yes,int no){
    uint64_t bits;if(ssa_is_const(cond,&bits)){ssa_jump(block,bits?yes:no);return;}
    SsaBlock *b=SB(block);b->term=SJ_BRANCH;b->cond=cond;ssa_edge(block,yes);ssa_edge(block,no);
}
static int ssa_value(SsaFrame *F,BackendValue *v,int *cur);
static int ssa_operand(SsaFrame *F,BackendValue *v,int *cur){int x=ssa_value(F,v,cur);if(x<0)ssa_bail();return x;}
static int ssa_scalar(SsaFrame *F,IRExpr *e,int *cur);
static void ssa_translate(SsaFrame *F,BackendFunction *bf,int from);
static bool ssa_logic_value(BackendValue *v){return v->kind==BV_BINARY&&(v->op==T_AND||v->op==T_OR);}
static void ssa_cond_scalar(SsaFrame *F,IRExpr *e,int cur,int yes,int no){
    if(e->kind==IV_UNARY&&e->op=='!'){ssa_cond_scalar(F,e->a,cur,no,yes);return;}
    if(e->kind==IV_BINARY&&(e->op==T_AND||e->op==T_OR)){
        int mid=ssa_block();
        if(e->op==T_AND)ssa_cond_scalar(F,e->a,cur,mid,no);else ssa_cond_scalar(F,e->a,cur,yes,mid);
        ssa_start(mid);ssa_cond_scalar(F,e->b,mid,yes,no);return;
    }
    int c=ssa_scalar(F,e,&cur);if(SV(c)->type!=ST_BOOL)ssa_bail();ssa_branch(cur,c,yes,no);
}
static void ssa_cond_value(SsaFrame *F,BackendValue *v,int cur,int yes,int no){
    if(v->temp)ssa_bail();
    if(v->kind==BV_SCALAR){ssa_cond_scalar(F,v->scalar,cur,yes,no);return;}
    if(v->kind==BV_UNARY&&v->op=='!'){ssa_cond_value(F,v->a,cur,no,yes);return;}
    if(ssa_logic_value(v)){
        int mid=ssa_block();
        if(v->op==T_AND)ssa_cond_value(F,v->a,cur,mid,no);else ssa_cond_value(F,v->a,cur,yes,mid);
        ssa_start(mid);ssa_cond_value(F,v->b,mid,yes,no);return;
    }
    int c=ssa_operand(F,v,&cur);if(SV(c)->type!=ST_BOOL)ssa_bail();ssa_branch(cur,c,yes,no);
}
/* A lazy && / || used as a value: both arms write a temporary variable. */
static int ssa_logic_join(int tmp,int yes,int no,int *cur){
    int join=ssa_block();
    ssa_start(yes);ssa_write(tmp,yes,ssa_const(ST_BOOL,1));ssa_jump(yes,join);
    ssa_start(no);ssa_write(tmp,no,ssa_const(ST_BOOL,0));ssa_jump(no,join);
    ssa_start(join);*cur=join;return ssa_read(tmp,join);
}
static int ssa_trap_block(int reason,Token *site){int b=ssa_block();ssa_start(b);SB(b)->term=SJ_TRAP;SB(b)->reason=reason;SB(b)->site=site;return b;}
/* value struct: scalar replacement. A value of a `value struct` with only
 * scalar fields is a tuple of SSA values, one per field (at most 8); a local
 * of that type is one SSA variable per field. It never touches memory unless
 * it is stored into an object, an array or a pointer. */
/* tagged: an enum by value, kept as raw qwords (tag first): its variants
 * share the words, each field in its own word (see layout_value). */
#define SSA_PARTS 32
typedef struct {int n,offset[SSA_PARTS];Type ty[SSA_PARTS];bool tagged;} SsaLayout;
/* Values kept as a tuple of SSA values: value structs and slices. */
static bool ssa_agg(Type t){return slice_type(t)||(!t.depth&&value_type(t));}
static void ssa_layout(Type t,SsaLayout *L);
static int ssa_agg_var(SsaFrame *F,Var *local,SsaLayout *L);
static void ssa_aggregate(SsaFrame *F,BackendValue *v,int *cur,SsaLayout *L,int *out);
static int ssa_call_value(SsaFrame *F,BackendValue *v,int *cur,int *out);
static void ssa_local_set(SsaFrame *F,Var *local,int block,int x);
static bool ssa_can_inline(SsaFrame *F,Function *callee){
    if(!ssa_inlining||!callee->ssa)return false;
    /* Value struct functions have no out-of-line body: they are inlined
     * whenever possible, larger and deeper, outside the budget. */
    bool only=((SsaFunction*)callee->ssa)->aggregate;
    if(F->depth>=(only?6:3)||(!only&&ssa_inline_budget<=0)||callee->ssa_size>(only?160:48))return false;
    for(SsaFrame *f=F;f;f=f->parent)if(f->fn==callee)return false;
    return true;
}
static void ssa_frame_init(SsaFrame *F,Function *fn){
    F->fn=fn;F->bf=backend_function(fn);F->nvars=fn->params.n+fn->vars.n;
    F->vars=mem((size_t)(F->nvars?F->nvars:1)*sizeof(Var*));F->index=mem((size_t)(F->nvars?F->nvars:1)*sizeof(int));
    for(int i=0;i<fn->params.n;i++)F->vars[i]=fn->params.v[i];
    for(int i=0;i<fn->vars.n;i++)F->vars[fn->params.n+i]=fn->vars.v[i];
    F->slot=mem((size_t)(F->nvars?F->nvars:1)*sizeof(int));
    for(int i=0;i<F->nvars;i++)F->index[i]=F->slot[i]=-1;
    F->result_var=-1;F->cont=-1;F->self_var=-1;F->result_agg=-1;
}
static bool ssa_value_result(Function *f){return ssa_agg(f->result);}
static int ssa_result_vars(Type t){SsaLayout L;ssa_layout(t,&L);int base=S->var_types.n;for(int k=0;k<L.n;k++)ssa_new_var(ssa_type_of(L.ty[k]));return base;}
/* args include the receiver first when the callee is a method. dynamic: the
 * target comes from the receiver's vtable (slot), never inlined. */
/* aggs[i] (optional): the fields of a value struct argument; such a call
 * must be inlined. */
/* out (optional): receives the fields of a value struct result; such a
 * call must be inlined too. */
static int ssa_call_aggs(SsaFrame *F,Function *callee,int n,int *args,int **aggs,int *out,int type,Token *site,int *cur,bool dynamic,int slot){
    if(callee->callback||(callee->foreign&&(aggs||out)))ssa_bail();
    if(out?!ssa_value_result(callee):ssa_type_of(callee->result)!=type)ssa_bail();
    int receiver=callee->owner?1:0;bool inlined=!dynamic&&ssa_can_inline(F,callee);
    SsaLayout R={0};if(out)ssa_layout(callee->result,&R);
    bool flat=out!=NULL;
    if(callee->params.n+receiver!=n)ssa_bail();
    if(receiver&&SV(args[0])->type!=ST_REF)ssa_bail();
    for(int i=receiver;i<n;i++){
        Var *p=callee->params.v[i-receiver];
        if(aggs&&aggs[i]){if(!ssa_agg(p->ty))ssa_bail();flat=true;continue;}
        if(inline_type(p->ty)||ssa_type_of(p->ty)!=SV(args[i])->type)ssa_bail();
    }
    if(inlined){
        SsaFrame G={0};ssa_frame_init(&G,callee);G.parent=F;G.depth=F->depth+1;if(!((SsaFunction*)callee->ssa)->aggregate)ssa_inline_budget-=callee->ssa_size;
        if(receiver){G.self_var=ssa_new_var(ST_REF);ssa_write(G.self_var,*cur,args[0]);}
        for(int i=receiver;i<n;i++){
            Var *p=callee->params.v[i-receiver];
            if(aggs&&aggs[i]){SsaLayout L;int base=ssa_agg_var(&G,p,&L);for(int k=0;k<L.n;k++)ssa_write(base+k,*cur,aggs[i][k]);}
            else ssa_local_set(&G,p,*cur,args[i]);
        }
        if(out)G.result_agg=ssa_result_vars(callee->result);
        else if(type!=ST_VOID)G.result_var=ssa_new_var(type);
        G.cont=ssa_block();ssa_translate(&G,G.bf,*cur);
        ssa_start(G.cont);*cur=G.cont;
        if(out){SsaLayout L;ssa_layout(callee->result,&L);for(int k=0;k<L.n;k++)out[k]=ssa_read(G.result_agg+k,G.cont);return -1;}
        return type!=ST_VOID?ssa_read(G.result_var,G.cont):-1;
    }
    if(flat){
        /* Aggregates travel as their scalars (see SsaFunction.flat); the
         * result's scalars are SV_PART values right after the call. */
        IntVec flat_args={0};
        for(int i=0;i<n;i++){
            if(aggs&&aggs[i]){SsaLayout L;ssa_layout(((Var*)callee->params.v[i-receiver])->ty,&L);for(int k=0;k<L.n;k++)ipush(&flat_args,aggs[i][k]);}
            else ipush(&flat_args,args[i]);
        }
        int v=ssa_new(SV_CALL,out?ST_VOID:type,*cur);SsaValue *c=SV(v);c->callee=callee;c->site=site;c->nargs=flat_args.n;c->args=flat_args.v?flat_args.v:mem(sizeof(int));
        c->mode=dynamic;c->op=slot;c->ty=callee->result;c->flat=true;c->scale=R.n;S->leaf=false;
        if(out)for(int k=0;k<R.n;k++){int p=ssa_new(SV_PART,ssa_type_of(R.ty[k]),*cur);SsaValue *x=SV(p);x->op=v;x->imm=(uint64_t)k;x->ty=R.ty[k];out[k]=p;}
        return out?-1:v;
    }
    int v=ssa_new(SV_CALL,type,*cur);SsaValue *c=SV(v);c->callee=callee;c->site=site;c->nargs=n;c->args=mem((size_t)(n?n:1)*sizeof(int));
    c->mode=dynamic;c->op=slot;c->ty=callee->result;
    for(int i=0;i<n;i++)c->args[i]=args[i];
    S->leaf=false;return v;
}
static int ssa_call(SsaFrame *F,Function *callee,int n,int *args,int type,Token *site,int *cur,bool dynamic,int slot){
    return ssa_call_aggs(F,callee,n,args,NULL,NULL,type,site,cur,dynamic,slot);
}
static bool ssa_same_kind(Type a,Type b){return a.kind==b.kind&&a.depth==b.depth;}
/* Every value of `from` is already a valid `to` value (same bits). */
static bool ssa_widens(Type from,Type to){
    if(from.depth||to.depth)return false;
    switch(from.kind){
    case TY_I8:return to.kind==TY_I16||to.kind==TY_I32;
    case TY_I16:return to.kind==TY_I32;
    case TY_U8:return to.kind==TY_I16||to.kind==TY_I32||to.kind==TY_U16||to.kind==TY_U32;
    case TY_U16:return to.kind==TY_I32||to.kind==TY_U32;
    default:return false;
    }
}
/* to/from: language types of the cast. */
static int ssa_cast(int op,Type to,Type from,int a,int block){
    int tc=ssa_type_of(to),fc=SV(a)->type;uint64_t x;
    if(ssa_f32(to)||ssa_f32(from)){
        if(fc==ST_REF||fc==ST_VOID||fc==ST_STR||tc==ST_REF||tc==ST_VOID||tc==ST_STR)ssa_bail();
        if(op==T_BOOL&&tc!=ST_BOOL)ssa_bail();
        if(op!=T_BOOL&&ssa_same_kind(to,from))return a;
        int v=ssa_new(SV_CAST,tc,block);SsaValue *c=SV(v);c->op=op;c->a=a;c->ty=to;c->aty=from;return v;
    }
    if(fc==ST_REF||tc==ST_REF||fc==ST_VOID||tc==ST_VOID||fc==ST_STR||tc==ST_STR)ssa_bail();
    if(op==T_BOOL){
        if(tc!=ST_BOOL)ssa_bail();
        if(fc==ST_BOOL)return a;
        if(fc==ST_INT)return ssa_binary(T_NE,type_bool,from,a,ssa_const(ST_INT,0),NULL,block);
    }else if(tc==ST_BOOL)ssa_bail();
    else if(tc==ST_F64&&fc==ST_F64)return a;
    else if(tc==ST_INT&&(fc==ST_INT||fc==ST_BOOL)){
        if(ssa_is_const(a,&x))return ssa_const(ST_INT,ssa_norm(to,x));
        if(fc==ST_INT&&!ssa_narrow(to))return a;
        if(fc==ST_INT&&ssa_widens(from,to))return a;
    }
    int v=ssa_new(SV_CAST,tc,block);SsaValue *c=SV(v);c->op=op;c->a=a;c->ty=to;c->aty=from;return v;
}
/* A value written to a narrow integer slot (local, field, parameter, result)
 * takes that width, as the accumulator's stores do. */
static int ssa_coerce(int x,Type from,Type to,int block){
    if(!ssa_narrow(to)||SV(x)->type!=ST_INT||ssa_same_kind(from,to))return x;
    return ssa_cast(T_NUMTYPE,to,from,x,block);
}
static int ssa_operand_as(SsaFrame *F,BackendValue *v,int *cur,Type to){int x=ssa_operand(F,v,cur);return ssa_coerce(x,v->type,to,*cur);}
/* ---- memory ---- */
typedef struct {int base,index,scale,mem;int32_t disp;} SsaAddr;
static void ssa_nullchk(int value,Token *site,int block){
    if(SV(value)->nonnull)return;
    int c=ssa_new(SV_NULLCHK,ST_VOID,block);SV(c)->a=value;SV(c)->site=site;
}
/* reason: trap code (0 = 9, an index outside an array or slice). */
static int ssa_boundchk(int index,int length,Token *site,int block){
    int c=ssa_new(SV_BOUNDCHK,ST_VOID,block);SV(c)->a=index;SV(c)->b=length;SV(c)->site=site;return c;
}
static int ssa_mk_load(SsaAddr *ad,Type ty,int block){
    int v=ssa_new(SV_LOAD,ssa_type_of(ty),block);SsaValue *x=SV(v);
    x->a=ad->base;x->b=ad->index;x->scale=ad->scale;x->imm=(uint64_t)(int64_t)ad->disp;x->mem=ad->mem;x->ty=ty;return v;
}
static void ssa_mk_store(SsaAddr *ad,Type ty,int value,int block){
    if(SV(value)->type!=ssa_type_of(ty))ssa_bail();
    int v=ssa_new(SV_STORE,ST_VOID,block);SsaValue *x=SV(v);
    x->a=ad->base;x->b=ad->index;x->scale=ad->scale;x->imm=(uint64_t)(int64_t)ad->disp;x->mem=ad->mem;x->ty=ty;
    x->nargs=1;x->args=mem(sizeof(int));x->args[0]=value;
}
/* A local whose address is taken (&x) lives in its own frame qword: reads
 * and writes are raw loads and stores through SV_FRAME (lea of the slot),
 * which pointer stores and calls invalidate like any raw memory. */
static int ssa_frame_addr(SsaFrame *F,Var *local,int block){
    if(inline_type(local->ty)||ssa_agg(local->ty)||value_size(local->ty)>8)ssa_bail();
    for(int i=0;i<F->nvars;i++)if(F->vars[i]==local){
        if(F->slot[i]<0)F->slot[i]=S->slots++;
        int v=ssa_new(SV_FRAME,ST_REF,block);SsaValue *x=SV(v);x->imm=(uint64_t)F->slot[i];x->nonnull=true;x->ty=pointer(local->ty);return v;
    }
    ssa_bail();return -1;
}
static int ssa_local_get(SsaFrame *F,Var *local,int block){
    if(!local->address_taken)return ssa_read(ssa_var(F,local),block);
    SsaAddr ad={ssa_frame_addr(F,local,block),-1,1,SM_RAW,0};return ssa_mk_load(&ad,local->ty,block);
}
static void ssa_local_set(SsaFrame *F,Var *local,int block,int x){
    if(SV(x)->type!=ssa_type_of(local->ty))ssa_bail();
    if(!local->address_taken){ssa_write(ssa_var(F,local),block,x);return;}
    SsaAddr ad={ssa_frame_addr(F,local,block),-1,1,SM_RAW,0};ssa_mk_store(&ad,local->ty,x,block);
}
static int ssa_log2(int size){return size==1?0:size==2?1:size==4?2:size==8?3:-1;}
/* Element i of `size` bytes as index*scale (scale 1, 2, 4 or 8). */
static void ssa_scaled(int i,int size,int block,int *index,int *scale){
    int s=size%8==0?8:size%4==0?4:size%2==0?2:1;*scale=s;
    *index=size==s?i:ssa_binary('*',type_i64,type_i64,i,ssa_const(ST_INT,(uint64_t)(size/s)),NULL,block);
}
/* Elements in a buffer of `bytes` bytes (unsigned, as the old emitter). */
static int ssa_count_of(int bytes,int size,int block){
    if(size==1)return bytes;
    if(ssa_log2(size)>0)return ssa_binary(T_SHR,ssa_u64,ssa_u64,bytes,ssa_const(ST_INT,(uint64_t)ssa_log2(size)),NULL,block);
    return ssa_binary('/',ssa_u64,ssa_u64,bytes,ssa_const(ST_INT,(uint64_t)size),NULL,block);
}
static void ssa_address(SsaFrame *F,BackendValue *v,int *cur,SsaAddr *out){
    switch(v->kind){
    case BV_ADDR_FIELD:{
        BackendValue *base=v->a;if(base->kind==BV_MATERIALIZE)ssa_bail();
        int b=ssa_operand(F,base,cur);if(SV(b)->type!=ST_REF)ssa_bail();
        if(v->nonnull&&base->kind!=BV_SELF)ssa_nullchk(b,v->site,*cur);
        out->base=b;out->index=-1;out->scale=1;out->disp=v->offset;out->mem=object(base->type)?SM_FIELD:SM_RAW;return;
    }
    case BV_ADDR_INDEX:{
        int size=value_size(v->element);if(inline_type(v->element)&&!ssa_agg(v->element))ssa_bail();
        if(v->mode==BM_SLICE){
            /* A slice may point anywhere (buffers, collection data, text). */
            SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,v->a,cur,&L,parts);int i=ssa_operand(F,v->b,cur);if(SV(i)->type!=ST_INT)ssa_bail();
            if(v->checked)ssa_boundchk(i,parts[1],v->site,*cur);
            out->base=parts[0];ssa_scaled(i,size,*cur,&out->index,&out->scale);out->disp=0;out->mem=SM_RAW;return;
        }
        int b=ssa_operand(F,v->a,cur),i=ssa_operand(F,v->b,cur);
        if(SV(b)->type!=ST_REF||SV(i)->type!=ST_INT)ssa_bail();
        Type data_type=v->element;data_type.depth++;
        if(v->mode==BM_COLLECTION){
            if(v->checked){
                ssa_nullchk(b,v->site,*cur);
                SsaAddr h={b,-1,1,SM_FIELD,8};ssa_boundchk(i,ssa_mk_load(&h,type_i64,*cur),v->site,*cur);
            }
            SsaAddr d={b,-1,1,SM_FIELD,24};int data=ssa_mk_load(&d,data_type,*cur);
            out->base=data;ssa_scaled(i,size,*cur,&out->index,&out->scale);out->disp=0;out->mem=SM_ELEM;return;
        }
        if(v->mode==BM_BUFFER){
            if(v->checked){
                ssa_nullchk(b,v->site,*cur);
                SsaAddr h={b,-1,1,SM_FIELD,-16};int bytes=ssa_mk_load(&h,type_i64,*cur);
                ssa_boundchk(i,ssa_count_of(bytes,size,*cur),v->site,*cur);
            }
            out->base=b;ssa_scaled(i,size,*cur,&out->index,&out->scale);out->disp=0;out->mem=SM_ELEM;return;
        }
        if(v->checked)ssa_nullchk(b,v->site,*cur);
        /* The buffers of the intrinsic collections (`self._data[i]`) come
         * only from alloc: they never overlap an object's fields (see also
         * ssa_fresh_buffers). */
        bool own=(v->a->kind==BV_LOAD&&v->a->a->kind==BV_ADDR_FIELD&&collection_of(v->a->a->a->type));
        out->base=b;ssa_scaled(i,size,*cur,&out->index,&out->scale);out->disp=0;out->mem=own?SM_ELEM:SM_RAW;return;
    }
    case BV_ADDR_LOCAL:
        if(!v->local->address_taken)ssa_bail();
        out->base=ssa_frame_addr(F,v->local,*cur);out->index=-1;out->scale=1;out->disp=0;out->mem=SM_RAW;return;
    case BV_ADDR_DEREF:{
        int b=ssa_operand(F,v->a,cur);if(SV(b)->type!=ST_REF)ssa_bail();ssa_nullchk(b,v->site,*cur);
        out->base=b;out->index=-1;out->scale=1;out->disp=0;out->mem=SM_RAW;return;
    }
    default:ssa_bail_kind=v->kind;ssa_bail();
    }
}
static void ssa_drop(int value,Type ty,int block);
/* try_new: reserve first (null on refusal, SV_ALLOC.op 1), then evaluate
 * every argument once; on refusal the owned ones are dropped in reverse. */
static int ssa_try_construct(SsaFrame *F,BackendValue *v,int *cur){
    Class *c=v->layout;int n=v->arguments.n;bool fields=v->tagged||c->record||c->closure;
    if(fields&&v->fields.n<n)ssa_bail();
    int obj=ssa_new(SV_ALLOC,ST_REF,*cur);SsaValue *x=SV(obj);x->bv=v;x->site=v->site;x->op=1;x->ty=v->type;S->leaf=false;
    int *args=mem((size_t)(n+1)*sizeof(int));args[0]=obj;int **aggs=NULL;
    for(int i=0;i<n;i++){
        BackendValue *arg=v->arguments.v[i];
        if(ssa_agg(arg->type)){
            if(!aggs)aggs=mem((size_t)(n+1)*sizeof(int*));
            aggs[i+1]=mem(SSA_PARTS*sizeof(int));SsaLayout L;ssa_aggregate(F,arg,cur,&L,aggs[i+1]);args[i+1]=-1;continue;
        }
        if(inline_type(arg->type))ssa_bail();
        args[i+1]=fields?ssa_operand_as(F,arg,cur,((Field*)v->fields.v[i])->ty):ssa_operand(F,arg,cur);
    }
    int ok=ssa_block(),failed=ssa_block(),join=ssa_block();
    ssa_branch(*cur,ssa_binary(T_NE,type_bool,v->type,obj,ssa_const(ST_REF,0),NULL,*cur),ok,failed);
    int at=ok;ssa_start(ok);
    if(fields){
        for(int i=0;i<n;i++){
            Field *field=v->fields.v[i];
            if(aggs&&aggs[i+1]){
                if(!ssa_agg(field->ty))ssa_bail();SsaLayout L;ssa_layout(field->ty,&L);
                for(int k=0;k<L.n;k++){SsaAddr ad={obj,-1,1,SM_FIELD,field->offset+L.offset[k]};ssa_mk_store(&ad,L.ty[k],aggs[i+1][k],at);}
                continue;
            }
            if(inline_type(field->ty))ssa_bail();SsaAddr ad={obj,-1,1,SM_FIELD,field->offset};ssa_mk_store(&ad,field->ty,args[i+1],at);
        }
    }else if(v->callee)ssa_call_aggs(F,v->callee,n+1,args,aggs,NULL,ST_VOID,v->site,&at,false,0);
    else if(n)ssa_bail();
    ssa_jump(at,join);
    ssa_start(failed);
    for(int i=n-1;i>=0;i--){
        bool owned=fields?((Field*)v->fields.v[i])->owned:v->callee&&((Var*)v->callee->params.v[i])->ownership==1;
        if(owned&&args[i+1]>=0)ssa_drop(args[i+1],((BackendValue*)v->arguments.v[i])->type,failed);
    }
    ssa_jump(failed,join);
    ssa_start(join);*cur=join;free(args);return obj;
}
static int ssa_construct(SsaFrame *F,BackendValue *v,int *cur){
    Class *c=v->layout;
    if(!c||c->value)ssa_bail();
    if(v->temp)ssa_bail();
    if(v->op==T_TRY_NEW)return ssa_try_construct(F,v,cur);
    int obj=ssa_new(SV_ALLOC,ST_REF,*cur);SsaValue *x=SV(obj);x->bv=v;x->site=v->site;x->nonnull=true;x->ty=v->type;S->leaf=false;
    int n=v->arguments.n;
    if(v->tagged||c->record||c->closure){
        if(v->fields.n<n)ssa_bail();
        for(int i=0;i<n;i++){
            Field *field=v->fields.v[i];
            if(ssa_agg(field->ty)){
                SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,v->arguments.v[i],cur,&L,parts);
                for(int k=0;k<L.n;k++){SsaAddr ad={obj,-1,1,SM_FIELD,field->offset+L.offset[k]};ssa_mk_store(&ad,L.ty[k],parts[k],*cur);}
                continue;
            }
            if(inline_type(field->ty))ssa_bail();
            int a=ssa_operand_as(F,v->arguments.v[i],cur,field->ty);SsaAddr ad={obj,-1,1,SM_FIELD,field->offset};ssa_mk_store(&ad,field->ty,a,*cur);
        }
        return obj;
    }
    int *args=mem((size_t)(n+1)*sizeof(int));args[0]=obj;int **aggs=NULL;
    for(int i=0;i<n;i++){
        BackendValue *arg=v->arguments.v[i];
        if(ssa_agg(arg->type)){
            if(!aggs)aggs=mem((size_t)(n+1)*sizeof(int*));
            aggs[i+1]=mem(SSA_PARTS*sizeof(int));SsaLayout L;ssa_aggregate(F,arg,cur,&L,aggs[i+1]);args[i+1]=-1;continue;
        }
        args[i+1]=ssa_operand(F,arg,cur);
    }
    if(v->callee)ssa_call_aggs(F,v->callee,n+1,args,aggs,NULL,ST_VOID,v->site,cur,false,0);
    else if(n)ssa_bail();
    free(args);return obj;
}
static void ssa_layout(Type t,SsaLayout *L){
    if(slice_type(t)){
        /* A slice is (pointer to the first element, count). */
        Type data=slice_element(t);if(inline_type(data))ssa_bail();data.depth++;
        L->n=2;L->offset[0]=0;L->ty[0]=data;L->offset[1]=8;L->ty[1]=type_i64;L->tagged=false;return;
    }
    if(!value_type(t))ssa_bail();
    int size=value_size(t);Class *c=find_class(t.name);L->tagged=c->tagged;
    if(c->tagged){
        if(size>64||size%8)ssa_bail();
        L->n=size/8;for(int k=0;k<L->n;k++){L->offset[k]=8*k;L->ty[k]=ssa_u64;}
        return;
    }
    L->n=0;
    for(int i=0;i<c->fields.n;i++){
        Field *f=c->fields.v[i];if(f->owned)ssa_bail();
        if(ssa_agg(f->ty)){
            /* A nested value struct or slice: its scalars at their offsets. */
            SsaLayout M;ssa_layout(f->ty,&M);if(M.tagged||L->n+M.n>SSA_PARTS)ssa_bail();
            for(int k=0;k<M.n;k++){L->offset[L->n]=f->offset+M.offset[k];L->ty[L->n]=M.ty[k];L->n++;}
            continue;
        }
        if(L->n>=SSA_PARTS||inline_type(f->ty))ssa_bail();
        ssa_type_of(f->ty);
        if(ssa_type_of(f->ty)==ST_VOID)ssa_bail();
        L->offset[L->n]=f->offset;L->ty[L->n]=f->ty;L->n++;
    }
}
static int ssa_agg_var(SsaFrame *F,Var *local,SsaLayout *L){
    ssa_layout(local->ty,L);
    for(int i=0;i<F->nvars;i++)if(F->vars[i]==local){
        if(local->address_taken)ssa_bail();
        if(F->index[i]<0){F->index[i]=S->var_types.n;for(int k=0;k<L->n;k++)ssa_new_var(ssa_type_of(L->ty[k]));}
        return F->index[i];
    }
    ssa_bail();return -1;
}
static int ssa_agg_field(SsaLayout *L,int offset,Type ty){
    if(L->tagged)ssa_bail();
    for(int k=0;k<L->n;k++)if(L->offset[k]==offset&&ssa_same_kind(L->ty[k],ty))return k;
    ssa_bail();return -1;
}
/* Same bits as another kind of value (int <-> f64, reference or bool). */
static int ssa_bits(int x,int type,int block){
    if(SV(x)->type==type)return x;
    if(SV(x)->kind==SV_CONST)return ssa_const(type,SV(x)->imm);
    int v=ssa_new(SV_BITS,type,block);SV(v)->a=x;SV(v)->ty=type==ST_INT?ssa_u64:type==ST_F64?(Type){TY_F64,0,NULL,NULL}:type==ST_BOOL?type_bool:pointer(type_u8);return v;
}
static Type ssa_unsigned_of(Type t){
    switch(scalar_bytes(t)){case 1:return type_u8;case 2:return (Type){TY_U16,0,NULL,NULL};case 4:return (Type){TY_U32,0,NULL,NULL};default:return ssa_u64;}
}
/* A scalar field as the qword of a tagged value: narrow integers with
 * their upper bytes clear, as the old emitter's sized stores leave them. */
static int ssa_to_word(int x,Type ty,int block){
    int type=ssa_type_of(ty);if(SV(x)->type!=type)ssa_bail();
    if(type==ST_INT)return ssa_narrow(ty)?ssa_cast(T_NUMTYPE,ssa_unsigned_of(ty),ty,x,block):x;
    return ssa_bits(x,ST_INT,block);
}
static int ssa_from_word(int w,Type ty,int block){
    int type=ssa_type_of(ty);
    if(type==ST_INT)return ssa_narrow(ty)?ssa_cast(T_NUMTYPE,ty,ssa_u64,w,block):w;
    if(type==ST_VOID)ssa_bail();
    return ssa_bits(w,type,block);
}
/* The word of a field of a tagged value (its own qword). */
static int ssa_tag_word(SsaLayout *L,int offset,Type ty){
    if(offset%8||offset<8||offset/8>=L->n||inline_type(ty)||value_size(ty)>8)ssa_bail();
    return offset/8;
}
/* `p.x` where p is a value held in SSA variables. */
static bool ssa_value_field(BackendValue *address){
    return address->kind==BV_ADDR_FIELD&&!address->a->type.depth&&value_type(address->a->type);
}
/* base + index*size as a reference (the address of an element). */
static int ssa_ptradd(int base,int index,int size,Type ty,int block){
    uint64_t k;if(ssa_is_const(index,&k)&&!k)return base;
    int v=ssa_new(SV_PTRADD,ST_REF,block);SsaValue *x=SV(v);x->a=base;x->b=index;x->scale=size;x->imm=(uint64_t)size;x->ty=ty;x->nonnull=SV(base)->nonnull;return v;
}
static void ssa_aggregate(SsaFrame *F,BackendValue *v,int *cur,SsaLayout *L,int *out){
    ssa_layout(v->type,L);
    switch(v->kind){
    case BV_LOCAL:{int base=ssa_agg_var(F,v->local,L);for(int k=0;k<L->n;k++)out[k]=ssa_read(base+k,*cur);return;}
    case BV_MATERIALIZE:{SsaLayout M;ssa_aggregate(F,v->a,cur,&M,out);return;}
    case BV_CONSTRUCT:{
        Class *c=v->layout;if(!c||!c->value||v->op==T_TRY_NEW||v->fields.n<v->arguments.n)ssa_bail();
        for(int k=0;k<L->n;k++)out[k]=ssa_const(ssa_type_of(L->ty[k]),0);
        if(L->tagged){
            if(!v->tagged)ssa_bail();
            out[0]=ssa_const(ST_INT,(uint64_t)(int64_t)v->offset);
            for(int i=0;i<v->arguments.n;i++){
                Field *f=v->fields.v[i];
                if(ssa_agg(f->ty)){
                    /* A value or slice inside a variant: one word per scalar. */
                    SsaLayout M;int parts[SSA_PARTS];ssa_aggregate(F,v->arguments.v[i],cur,&M,parts);
                    for(int k=0;k<M.n;k++)out[ssa_tag_word(L,f->offset+M.offset[k],M.ty[k])]=ssa_to_word(parts[k],M.ty[k],*cur);
                    continue;
                }
                int k=ssa_tag_word(L,f->offset,f->ty);
                int x=ssa_operand_as(F,v->arguments.v[i],cur,f->ty);out[k]=ssa_to_word(x,f->ty,*cur);
            }
            return;
        }
        if(v->tagged)ssa_bail();
        for(int i=0;i<v->arguments.n;i++){
            Field *f=v->fields.v[i];
            if(ssa_agg(f->ty)){
                SsaLayout M;int parts[SSA_PARTS];ssa_aggregate(F,v->arguments.v[i],cur,&M,parts);
                for(int k=0;k<M.n;k++)out[ssa_agg_field(L,f->offset+M.offset[k],M.ty[k])]=parts[k];
                continue;
            }
            int k=ssa_agg_field(L,f->offset,f->ty);
            int x=ssa_operand_as(F,v->arguments.v[i],cur,f->ty);if(SV(x)->type!=ssa_type_of(f->ty))ssa_bail();out[k]=x;
        }
        return;
    }
    case BV_CALL:ssa_call_value(F,v,cur,out);return;
    case BV_UTF8:{
        int a=ssa_new(SV_ADDR,ST_REF,*cur);SsaValue *x=SV(a);x->text=v->text;x->length=v->length;x->nonnull=true;x->ty=L->ty[0];
        out[0]=a;out[1]=ssa_const(ST_INT,(uint64_t)v->length);return;
    }
    case BV_SLICE:{
        /* source[start, count]: start <= length and count <= length - start
         * (trap 9 as the old emitter), then a new pointer. */
        int size=value_size(v->element),data,length;if(v->mode==BM_COLLECTION)ssa_bail();
        if(v->mode==BM_SLICE){SsaLayout M;int parts[SSA_PARTS];ssa_aggregate(F,v->a,cur,&M,parts);data=parts[0];length=parts[1];}
        else{
            data=ssa_operand(F,v->a,cur);if(SV(data)->type!=ST_REF)ssa_bail();ssa_nullchk(data,v->site,*cur);
            SsaAddr h={data,-1,1,SM_FIELD,-16};int bytes=ssa_mk_load(&h,type_i64,*cur);
            length=ssa_count_of(bytes,size,*cur);
        }
        int start=ssa_operand(F,v->arguments.v[1],cur),count=ssa_operand(F,v->arguments.v[2],cur);
        if(SV(start)->type!=ST_INT||SV(count)->type!=ST_INT)ssa_bail();
        ssa_boundchk(start,ssa_binary('+',type_i64,type_i64,length,ssa_const(ST_INT,1),NULL,*cur),v->site,*cur);
        int rest=ssa_binary('-',type_i64,type_i64,length,start,NULL,*cur);
        ssa_boundchk(count,ssa_binary('+',type_i64,type_i64,rest,ssa_const(ST_INT,1),NULL,*cur),v->site,*cur);
        int index,scale;ssa_scaled(start,size,*cur,&index,&scale);
        out[0]=ssa_ptradd(data,index,scale,L->ty[0],*cur);out[1]=count;return;
    }
    case BV_LOAD:{
        if(ssa_value_field(v->a)){
            /* p.inner of a value held in SSA variables: its scalars. */
            SsaLayout P;int parts[SSA_PARTS];ssa_aggregate(F,v->a->a,cur,&P,parts);
            for(int k=0;k<L->n;k++){
                int off=v->a->offset+L->offset[k];
                out[k]=P.tagged?ssa_from_word(parts[ssa_tag_word(&P,off,L->ty[k])],L->ty[k],*cur):parts[ssa_agg_field(&P,off,L->ty[k])];
            }
            return;
        }
        SsaAddr ad;ssa_address(F,v->a,cur,&ad);
        for(int k=0;k<L->n;k++){SsaAddr e=ad;e.disp+=L->offset[k];out[k]=ssa_mk_load(&e,L->ty[k],*cur);}
        return;
    }
    default:ssa_bail();
    }
}

static int ssa_scalar(SsaFrame *F,IRExpr *e,int *cur){
    int type=ssa_type_of(e->type);
    switch(e->kind){
    case IV_CONSTANT:return ssa_const(type,e->value);
    case IV_LOCAL:return ssa_local_get(F,e->local,*cur);
    case IV_UNARY:{int a=ssa_scalar(F,e->a,cur);return ssa_unary_op(e->op,e->type,a,*cur);}
    case IV_BINARY:{
        if(e->op==T_AND||e->op==T_OR){
            if(type!=ST_BOOL)ssa_bail();int tmp=ssa_new_var(ST_BOOL),yes=ssa_block(),no=ssa_block();
            ssa_cond_scalar(F,e,*cur,yes,no);return ssa_logic_join(tmp,yes,no,cur);
        }
        int a=ssa_scalar(F,e->a,cur),b=ssa_scalar(F,e->b,cur);
        return ssa_binary(e->op,e->type,e->a->type,a,b,e->site,*cur);
    }
    case IV_CAST:{int a=ssa_scalar(F,e->a,cur);return ssa_cast(e->op,e->type,e->a->type,a,*cur);}
    case IV_CALL:{
        int n=e->arguments.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
        for(int i=0;i<n;i++)args[i]=ssa_scalar(F,e->arguments.v[i],cur);
        int v=ssa_call(F,e->callee,n,args,type,e->site,cur,false,0);free(args);if(v<0)ssa_bail();return v;
    }
    default:ssa_bail();return -1;
    }
}
/* Call through a closure (slot 0 of its vtable, the closure as receiver) or
 * a function pointer: SV_CALL without callee, mode SC_CLOSURE/SC_INDIRECT. */
static int ssa_call_target(SsaFrame *F,BackendValue *v,int *cur){
    if(inline_type(v->type)||v->temp)ssa_bail();
    /* Value struct and slice arguments: their scalars, passed by the stack
     * ABI as the address of a copy (ssa_flat_stack_call, v->tys). */
    int type=ssa_type_of(v->type),n=v->arguments.n+1;IntVec flat={0};Type *tys=mem((size_t)n*sizeof(Type));bool any=false;
    tys[0]=type_i64;ipush(&flat,ssa_operand(F,v->a,cur));if(SV(flat.v[0])->type!=ST_REF)ssa_bail();
    for(int i=0;i<v->arguments.n;i++){
        BackendValue *arg=v->arguments.v[i];tys[i+1]=arg->type;
        if(ssa_agg(arg->type)){SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,arg,cur,&L,parts);for(int k=0;k<L.n;k++)ipush(&flat,parts[k]);any=true;continue;}
        if(inline_type(arg->type))ssa_bail();
        int a=ssa_operand(F,arg,cur);if(SV(a)->type==ST_VOID)ssa_bail();ipush(&flat,a);
    }
    ssa_nullchk(flat.v[0],v->site,*cur);
    int x=ssa_new(SV_CALL,type,*cur);SsaValue *c=SV(x);c->site=v->site;c->nargs=flat.n;c->args=flat.v;
    c->mode=v->mode==BC_CLOSURE?SC_CLOSURE:SC_INDIRECT;c->op=0;c->ty=v->type;S->leaf=false;
    if(any){c->flat=true;c->tys=tys;c->imm=(uint64_t)n;}else free(tys);
    return x;
}
static int ssa_call_value(SsaFrame *F,BackendValue *v,int *cur,int *out){
        if(!out&&(v->mode==BC_CLOSURE||v->mode==BC_INDIRECT))return ssa_call_target(F,v,cur);
        if(!v->callee)ssa_bail();
        bool receiver=v->mode==BC_VIRTUAL||v->mode==BC_SUPER;
        if(!receiver&&(v->mode!=BC_DIRECT||v->callee->owner))ssa_bail();
        int type=out?ST_VOID:ssa_type_of(v->type),n=v->arguments.n+(receiver?1:0);int *args=mem((size_t)(n?n:1)*sizeof(int));
        int **aggs=NULL;
        if(receiver)args[0]=ssa_operand(F,v->a,cur);
        for(int i=0;i<v->arguments.n;i++){
            BackendValue *arg=v->arguments.v[i];int at=i+(receiver?1:0);
            if(ssa_agg(arg->type)){
                if(!aggs)aggs=mem((size_t)n*sizeof(int*));
                aggs[at]=mem(SSA_PARTS*sizeof(int));SsaLayout L;ssa_aggregate(F,arg,cur,&L,aggs[at]);args[at]=-1;
            }else args[at]=ssa_operand(F,arg,cur);
        }
        if(receiver){if(SV(args[0])->type!=ST_REF)ssa_bail();ssa_nullchk(args[0],v->site,*cur);}
        bool dynamic=v->mode==BC_VIRTUAL&&!backend_final_method(v->callee,v->offset);
        int r=ssa_call_aggs(F,v->callee,n,args,aggs,out,type,v->site,cur,dynamic,v->offset);free(args);return r;
}
/* ---- legacy text (`text`) ----
 * A thin pointer to NUL-terminated bytes, as in the old emitter; null reads
 * as "". Its length is not cached per local (the old emitter's length slot):
 * SV_STRLEN is a pure value, so value numbering and loop-invariant motion
 * compute it once. Comparison (SV_STREQ) and length are inline loops on
 * the scratch registers, like asrt_len and asrt_streq. */
static int ssa_text_literal(const char *text,size_t length,int block){
    int a=ssa_new(SV_ADDR,ST_STR,block);SsaValue *x=SV(a);x->text=text;x->length=length;x->nonnull=true;x->ty=type_str;return a;
}
static size_t ssa_text_bytes(SsaValue *x){const char *zero=memchr(x->text,0,x->length);return zero?(size_t)(zero-x->text):x->length;}
static bool ssa_text_known(int s){SsaValue *x=SV(s);return x->kind==SV_ADDR&&x->text&&!x->callee;}
static int ssa_strlen(int s,int block){
    if(SV(s)->type!=ST_STR)ssa_bail();
    if(ssa_text_known(s))return ssa_const(ST_INT,(uint64_t)ssa_text_bytes(SV(s)));
    if(SV(s)->kind==SV_CONST&&!SV(s)->imm)return ssa_const(ST_INT,0);
    int v=ssa_new(SV_STRLEN,ST_INT,block);SV(v)->a=s;SV(v)->ty=type_i64;return v;
}
static int ssa_streq(int op,int a,int b,int block){
    if(SV(a)->type!=ST_STR||SV(b)->type!=ST_STR||(op!=T_EQ&&op!=T_NE))ssa_bail();
    if(ssa_text_known(a)&&ssa_text_known(b)){
        size_t na=ssa_text_bytes(SV(a)),nb=ssa_text_bytes(SV(b));bool same=na==nb&&!memcmp(SV(a)->text,SV(b)->text,na);
        return ssa_const(ST_BOOL,same==(op==T_EQ));
    }
    int v=ssa_new(SV_STREQ,ST_BOOL,block);SsaValue *x=SV(v);x->op=op;x->a=a;x->b=b;x->ty=type_bool;x->aty=type_str;return v;
}
/* Runtime intrinsics (files, clock, arguments, `__assis_grow`): SV_RT with
 * the arguments in RDI, RSI, RDX as the old emitter passes them. A slice
 * argument of a transfer travels as its pointer, and its count as a fourth
 * value checked against the transfer size (trap 4), as for a buffer. */
static int ssa_runtime(SsaFrame *F,BackendValue *v,int *cur){
    int want;
    switch(v->op){
    case T_NOW:case T_CIVIL:case T_ARGC:case T_IO_ERROR:want=0;break;
    case T_SLEEP:case T_FILE_REMOVE:case T_FILE_SYNC:case T_ARG_LEN:case T_FILE_CLOSE:want=1;break;
    case T_FILE_REPLACE:case T_FILE_OPEN:case T_GROW:case T_READ:want=2;break;
    case T_FILE_READ:case T_FILE_WRITE:case T_ARG_COPY:case T_WRITE_BYTES:want=3;break;
    default:ssa_bail();return -1;
    }
    if(v->arguments.n!=want)ssa_bail();
    int type=ssa_type_of(v->type);if(type==ST_F64)ssa_bail();
    int *args=mem(4*sizeof(int)),n=want;args[3]=-1;
    for(int i=0;i<want;i++){
        BackendValue *a=v->arguments.v[i];
        if(slice_type(a->type)){
            if(want!=3||i!=1||v->mode!=BM_SLICE)ssa_bail();
            SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,a,cur,&L,parts);args[i]=parts[0];args[3]=parts[1];n=4;continue;
        }
        if(inline_type(a->type))ssa_bail();
        int x=ssa_operand(F,a,cur);if(SV(x)->type==ST_VOID||SV(x)->type==ST_F64)ssa_bail();args[i]=x;
    }
    if(want==3&&v->mode==BM_SLICE&&n!=4)ssa_bail();
    if(v->op==T_GROW&&value_size(v->element)<=0)ssa_bail();
    int x=ssa_new(SV_RT,type,*cur);SsaValue *r=SV(x);r->op=v->op;r->mode=v->mode;r->ty=v->type;r->aty=v->element;r->site=v->site;r->nargs=n;r->args=args;
    S->leaf=false;return x;
}
static int ssa_value(SsaFrame *F,BackendValue *v,int *cur){
    if(v->temp){ssa_bail_kind=v->kind;ssa_bail();}
    switch(v->kind){
    case BV_SCALAR:return ssa_scalar(F,v->scalar,cur);
    case BV_CONSTANT:return ssa_const(ssa_type_of(v->type),v->bits);
    case BV_STRING:return ssa_text_literal(v->text,v->length,*cur);
    case BV_STRING_INDEX:{
        /* s[i]: i below the length (unsigned, trap 6 as asrt_strbyte), then the byte. */
        int t=ssa_operand(F,v->a,cur),i=ssa_operand(F,v->b,cur);if(SV(t)->type!=ST_STR||SV(i)->type!=ST_INT)ssa_bail();
        SV(ssa_boundchk(i,ssa_strlen(t,*cur),v->site,*cur))->op=6;
        SsaAddr ad={t,i,1,SM_RAW,0};return ssa_mk_load(&ad,type_u8,*cur);
    }
    case BV_LOCAL:return ssa_local_get(F,v->local,*cur);
    case BV_ADDR_LOCAL:if(!v->local->address_taken)ssa_bail();return ssa_frame_addr(F,v->local,*cur);
    case BV_SELF:if(F->self_var<0)ssa_bail();return ssa_read(F->self_var,*cur);
    case BV_UNARY:{int a=ssa_operand(F,v->a,cur);return ssa_unary_op(v->op,v->type,a,*cur);}
    case BV_BINARY:{
        int type=ssa_type_of(v->type);
        if(ssa_logic_value(v)){
            if(type!=ST_BOOL)ssa_bail();int tmp=ssa_new_var(ST_BOOL),yes=ssa_block(),no=ssa_block();
            ssa_cond_value(F,v,*cur,yes,no);return ssa_logic_join(tmp,yes,no,cur);
        }
        int a=ssa_operand(F,v->a,cur),b=ssa_operand(F,v->b,cur);
        if(SV(a)->type==ST_STR)return ssa_streq(v->op,a,b,*cur);
        if((v->op=='+'||v->op=='-')&&v->a->type.depth&&!slice_type(v->a->type)&&SV(a)->type==ST_REF&&SV(b)->type==ST_INT&&ssa_type_of(v->type)==ST_REF){
            /* Pointer arithmetic: p + i and p - i move by whole elements. */
            int i=v->op=='-'?ssa_unary(SV_NEG,type_i64,b,*cur):b,index,scale;ssa_scaled(i,value_size(pointed(v->a->type)),*cur,&index,&scale);int x=ssa_ptradd(a,index,scale,v->type,*cur);
            if(x==a)return a;SV(x)->nonnull=false;return x;
        }
        return ssa_binary(v->op,v->type,v->a->type,a,b,v->site,*cur);
    }
    case BV_COND:{
        int type=ssa_type_of(v->type);if(type==ST_VOID)ssa_bail();
        int tmp=ssa_new_var(type),yes=ssa_block(),no=ssa_block(),join=ssa_block();
        ssa_cond_value(F,v->a,*cur,yes,no);
        int at=yes;ssa_start(yes);int x=ssa_operand(F,v->b,&at);if(SV(x)->type!=type)ssa_bail();ssa_write(tmp,at,x);ssa_jump(at,join);
        at=no;ssa_start(no);int y=ssa_operand(F,v->c,&at);if(SV(y)->type!=type)ssa_bail();ssa_write(tmp,at,y);ssa_jump(at,join);
        ssa_start(join);*cur=join;return ssa_read(tmp,join);
    }
    case BV_CAST:{
        if(v->arguments.n>1)ssa_bail();
        int a=ssa_operand(F,v->a,cur);return ssa_cast(v->op,v->type,v->a->type,a,*cur);
    }
    case BV_CALL:return ssa_call_value(F,v,cur,NULL);
    case BV_FUNCTION:{
        /* c_callback(f) is the address of the C entry, typed as an integer. */
        int type=ssa_type_of(v->type);if(!v->callee||(type!=ST_REF&&!(type==ST_INT&&v->mode&&value_size(v->type)==8)))ssa_bail();
        int a=ssa_new(SV_ADDR,type,*cur);SsaValue *x=SV(a);x->callee=v->callee;x->op=v->mode;x->nonnull=true;x->ty=v->type;return a;
    }
    case BV_LOAD:{
        if(inline_type(v->type))ssa_bail();
        if(ssa_value_field(v->a)){
            SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,v->a->a,cur,&L,parts);
            if(L.tagged)return ssa_from_word(parts[ssa_tag_word(&L,v->a->offset,v->type)],v->type,*cur);
            return parts[ssa_agg_field(&L,v->a->offset,v->type)];
        }
        if(v->a->kind==BV_ADDR_LOCAL)return ssa_local_get(F,v->a->local,*cur);
        SsaAddr ad;ssa_address(F,v->a,cur,&ad);return ssa_mk_load(&ad,v->type,*cur);
    }
    case BV_TAKE:{
        /* Move out of an owned slot: read it and leave null behind. */
        if(inline_type(v->type)||value_size(v->type)!=8||ssa_type_of(v->type)!=ST_REF)ssa_bail();
        if(v->a->kind==BV_ADDR_LOCAL){int x=ssa_local_get(F,v->a->local,*cur);ssa_local_set(F,v->a->local,*cur,ssa_const(ST_REF,0));return x;}
        SsaAddr ad;ssa_address(F,v->a,cur,&ad);int x=ssa_mk_load(&ad,v->type,*cur);ssa_mk_store(&ad,v->type,ssa_const(ST_REF,0),*cur);return x;
    }
    case BV_LENGTH:{
        if(slice_type(v->a->type)){SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,v->a,cur,&L,parts);return parts[1];}
        int b=ssa_operand(F,v->a,cur);if(SV(b)->type==ST_STR)return ssa_strlen(b,*cur);
        if(SV(b)->type!=ST_REF)ssa_bail();
        if(collection_of(v->a->type)){ssa_nullchk(b,v->site,*cur);SsaAddr h={b,-1,1,SM_FIELD,8};return ssa_mk_load(&h,type_i64,*cur);}
        if(v->a->type.depth&&!slice_type(v->a->type)){
            int size=value_size(pointed(v->a->type));
            ssa_nullchk(b,v->site,*cur);SsaAddr h={b,-1,1,SM_FIELD,-16};int bytes=ssa_mk_load(&h,type_i64,*cur);
            return ssa_count_of(bytes,size,*cur);
        }
        ssa_bail();return -1;
    }
    case BV_NONNULL:{
        /* text(p) too: a non-null pointer to bytes becomes legacy text. */
        int x=ssa_operand(F,v->a,cur);if(SV(x)->type!=ST_REF)ssa_bail();ssa_nullchk(x,v->site,*cur);
        int type=ssa_type_of(v->type);if(type==ST_REF)return x;if(type!=ST_STR)ssa_bail();
        int y=ssa_bits(x,ST_STR,*cur);SV(y)->ty=v->type;return y;
    }
    case BV_REINTERPRET:{
        /* bytes(t): the same pointer, as a pointer to its bytes. */
        int x=ssa_operand(F,v->a,cur),type=ssa_type_of(v->type),from=SV(x)->type;
        if(from!=type&&(from==ST_STR||from==ST_REF)&&(type==ST_STR||type==ST_REF)){int y=ssa_bits(x,type,*cur);SV(y)->ty=v->type;return y;}
        if(from!=type)ssa_bail();return x;
    }
    case BV_ASSERT:{
        /* A message (text) goes to stderr before the trap, as in the old emitter. */
        if(v->arguments.n>2)ssa_bail();
        int ok=ssa_block(),fail=ssa_trap_block(10,v->site);
        if(v->arguments.n==2){
            int at=fail,m=ssa_operand(F,v->arguments.v[1],&at);if(at!=fail||SV(m)->type!=ST_STR)ssa_bail();
            int p=ssa_new(SV_PRINT,ST_VOID,fail);SsaValue *x=SV(p);x->args=mem(sizeof(int));x->args[0]=m;x->nargs=1;x->tys=mem(sizeof(Type));x->tys[0]=type_str;x->imm=1;x->mode=2;S->leaf=false;
        }
        ssa_cond_value(F,v->a,*cur,ok,fail);ssa_start(ok);*cur=ok;return -1;
    }
    case BV_CONSTRUCT:return ssa_construct(F,v,cur);
    case BV_RUNTIME:return ssa_runtime(F,v,cur);
    case BV_TYPE_TEST:case BV_DOWNCAST:{
        /* `x is C` (bool) and `x as C` (x or null): the vtable word against
         * every class that matches; null never matches. */
        int x=ssa_operand(F,v->a,cur);if(SV(x)->type!=ST_REF)ssa_bail();
        int type=v->kind==BV_TYPE_TEST?ST_BOOL:ST_REF;if(ssa_type_of(v->type)!=type)ssa_bail();
        int r=ssa_new(SV_ISA,type,*cur);SsaValue *t=SV(r);t->a=x;t->bv=v;t->ty=v->type;return r;
    }
    case BV_ALLOC:{
        int count=ssa_operand(F,v->a,cur);if(SV(count)->type!=ST_INT||ssa_type_of(v->type)!=ST_REF)ssa_bail();
        int x=ssa_new(SV_RTALLOC,ST_REF,*cur);SsaValue *r=SV(x);r->a=count;r->op=v->op;r->ty=v->element;r->site=v->site;S->leaf=false;return x;
    }
    case BV_ARRAY:{
        int obj=ssa_operand(F,v->a,cur);
        for(int i=0;i<v->arguments.n;i++){
            BackendValue *e=v->arguments.v[i];
            if(ssa_agg(e->type)){int parts[SSA_PARTS],*aggs[2]={NULL,parts},args[2]={obj,-1};SsaLayout L;ssa_aggregate(F,e,cur,&L,parts);ssa_call_aggs(F,v->callee,2,args,aggs,NULL,ST_VOID,v->site,cur,false,0);continue;}
            int args[2]={obj,ssa_operand(F,e,cur)};ssa_call(F,v->callee,2,args,ST_VOID,v->site,cur,false,0);
        }
        return obj;
    }
    default:ssa_bail_kind=v->kind;ssa_bail();return -1;
    }
}
static void ssa_drop(int value,Type ty,int block){
    if(SV(value)->type!=ST_REF)ssa_bail();
    int d=ssa_new(SV_DROP,ST_VOID,block);SV(d)->a=value;SV(d)->ty=ty;S->leaf=false;
}
static void ssa_instruction(SsaFrame *F,BackendInstruction *op,int *cur){
    switch(op->kind){
    case BI_SITE:case BI_SCOPE_BEGIN:case BI_SCOPE_END:return;
    case BI_STORE_LOCAL:{
        if(ssa_agg(op->local->ty)){
            SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,op->value,cur,&L,parts);
            int base=ssa_agg_var(F,op->local,&L);for(int k=0;k<L.n;k++)ssa_write(base+k,*cur,parts[k]);return;
        }
        int x=ssa_operand_as(F,op->value,cur,op->local->ty);ssa_local_set(F,op->local,*cur,x);return;
    }
    case BI_STORE_MEMORY:{
        if(ssa_value_field(op->address)){
            /* p.x = v on a value struct local: rewrite one field variable. */
            BackendValue *base=op->address->a;if(base->kind!=BV_LOCAL||op->replace||inline_type(op->type))ssa_bail();
            SsaLayout L;int var=ssa_agg_var(F,base->local,&L)+ssa_agg_field(&L,op->address->offset,op->type),x;
            if(op->op=='=')x=ssa_operand_as(F,op->value,cur,op->type);
            else{int old=ssa_read(var,*cur);int r=ssa_operand(F,op->value,cur);x=ssa_binary(op->op,op->type,op->type,old,r,op->site,*cur);}
            if(SV(x)->type!=S->var_types.v[var])ssa_bail();ssa_write(var,*cur,x);return;
        }
        if(ssa_agg(op->type)){
            if(op->replace||op->op!='=')ssa_bail();
            SsaAddr ad;ssa_address(F,op->address,cur,&ad);SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,op->value,cur,&L,parts);
            for(int k=0;k<L.n;k++){SsaAddr e=ad;e.disp+=L.offset[k];ssa_mk_store(&e,L.ty[k],parts[k],*cur);}
            return;
        }
        if(inline_type(op->type))ssa_bail();
        SsaAddr ad;ssa_address(F,op->address,cur,&ad);int x;
        if(op->replace){
            /* Owned slot: the new value first, then the old one is released. */
            if(op->op!='=')ssa_bail();
            x=ssa_operand_as(F,op->value,cur,op->type);ssa_drop(ssa_mk_load(&ad,op->type,*cur),op->type,*cur);ssa_mk_store(&ad,op->type,x,*cur);return;
        }
        if(op->op=='=')x=ssa_operand_as(F,op->value,cur,op->type);
        else{int old=ssa_mk_load(&ad,op->type,*cur);int r=ssa_operand(F,op->value,cur);x=ssa_binary(op->op,op->type,op->type,old,r,op->site,*cur);}
        ssa_mk_store(&ad,op->type,x,*cur);return;
    }
    case BI_EVAL:
        /* A value struct result nobody reads: its scalars are simply unused. */
        if(ssa_agg(op->value->type)&&op->value->kind==BV_CALL){SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,op->value,cur,&L,parts);return;}
        ssa_value(F,op->value,cur);return;
    case BI_DROP_LOCAL:ssa_drop(ssa_local_get(F,op->local,*cur),op->type,*cur);return;
    case BI_DROP_VALUE:{int x=ssa_operand(F,op->value,cur);ssa_drop(x,op->type,*cur);return;}
    case BI_FREE_SLOT:{
        if(inline_type(op->type))ssa_bail();
        SsaAddr ad;ssa_address(F,op->address,cur,&ad);
        ssa_drop(ssa_mk_load(&ad,op->type,*cur),op->type,*cur);ssa_mk_store(&ad,op->type,ssa_const(ST_REF,0),*cur);return;
    }
    case BI_SAVE_RETURN:{
        /* `preserve` keeps the result while cleanups run: an SSA value
         * already survives them. */
        if(op->value&&F->result_agg>=0){
            SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,op->value,cur,&L,parts);
            for(int k=0;k<L.n;k++)ssa_write(F->result_agg+k,*cur,parts[k]);
            return;
        }
        if(op->value){int x=ssa_operand_as(F,op->value,cur,F->fn->result);if(F->result_var<0||SV(x)->type!=S->var_types.v[F->result_var])ssa_bail();ssa_write(F->result_var,*cur,x);}
        return;
    }
    case BI_PRINT:{
        /* A slice argument (text) takes two entries: pointer and count. */
        int n=op->values.n,m=0;bool flat=false;int *args=mem((size_t)(2*n+1)*sizeof(int));Type *tys=mem((size_t)(n?n:1)*sizeof(Type));
        for(int i=0;i<n;i++){
            BackendValue *v=op->values.v[i];tys[i]=v->type;
            if(v->kind==BV_STRING){int x=ssa_new(SV_STR,ST_STR,-1);SV(x)->text=v->text;SV(x)->length=v->length;args[m++]=x;}
            else if(slice_type(v->type)){
                Type e=slice_element(v->type);if(e.depth||(e.kind!=TY_U8&&e.kind!=TY_I8))ssa_bail();
                SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,v,cur,&L,parts);args[m++]=parts[0];args[m++]=parts[1];flat=true;
            }
            else{int x=ssa_operand(F,v,cur);if(SV(x)->type==ST_VOID)ssa_bail();args[m++]=x;}
        }
        int p=ssa_new(SV_PRINT,ST_VOID,*cur);SV(p)->op=op->op;SV(p)->args=args;SV(p)->nargs=m;SV(p)->tys=tys;SV(p)->imm=(uint64_t)n;SV(p)->flat=flat;S->leaf=false;return;
    }
    default:ssa_bail();
    }
}
static void ssa_translate(SsaFrame *F,BackendFunction *bf,int from){
    if(bf->source->foreign)ssa_bail();
    F->map=mem((size_t)(bf->blocks.n?bf->blocks.n:1)*sizeof(int));
    for(int i=0;i<bf->blocks.n;i++)F->map[i]=ssa_block();
    F->body=F->map[0];ssa_jump(from,F->body);
    for(int i=0;i<bf->layout.n;i++){
        BackendBlock *b=bf->layout.v[i];int cur=F->map[b->id];ssa_start(cur);
        for(int j=0;j<b->instructions.n;j++)ssa_instruction(F,b->instructions.v[j],&cur);
        switch(b->terminator){
        case BT_JUMP:ssa_jump(cur,F->map[b->yes]);break;
        case BT_BRANCH:ssa_cond_value(F,b->condition,cur,F->map[b->yes],F->map[b->no]);break;
        case BT_RETURN:
            if(F->parent)ssa_jump(cur,F->cont);
            else if(F->result_agg>=0){
                SB(cur)->term=SJ_RET;
                if(S->result_parts<=8){SB(cur)->ret=ssa_read(F->result_agg,cur);for(int q=1;q<S->result_parts;q++)SB(cur)->xret[q-1]=ssa_read(F->result_agg+q,cur);}
            }
            else{SB(cur)->term=SJ_RET;SB(cur)->ret=F->result_var>=0?ssa_read(F->result_var,cur):-1;}
            break;
        case BT_TAIL:{
            /* Every argument first, then the parameters (aggregates by field). */
            int n=b->arguments.n;int *args=mem((size_t)(n?n:1)*SSA_PARTS*sizeof(int));
            for(int k=0;k<n;k++){
                Var *p=bf->source->params.v[k];
                if(ssa_agg(p->ty)){SsaLayout L;ssa_aggregate(F,b->arguments.v[k],&cur,&L,args+SSA_PARTS*k);}
                else args[SSA_PARTS*k]=ssa_operand_as(F,b->arguments.v[k],&cur,p->ty);
            }
            for(int k=0;k<n;k++){
                Var *p=bf->source->params.v[k];
                if(ssa_agg(p->ty)){SsaLayout L;int base=ssa_agg_var(F,p,&L);for(int q=0;q<L.n;q++){if(SV(args[SSA_PARTS*k+q])->type!=S->var_types.v[base+q])ssa_bail();ssa_write(base+q,cur,args[SSA_PARTS*k+q]);}continue;}
                ssa_local_set(F,p,cur,args[SSA_PARTS*k]);
            }
            free(args);ssa_jump(cur,F->body);break;
        }
        case BT_TRAP:case BT_UNREACHABLE:SB(cur)->term=SJ_TRAP;SB(cur)->site=b->site;break;
        case BT_MATCH:{
            /* The tag is the first qword of a tagged object; no arm: trap 10. */
            int tag,at;
            if(ssa_agg(b->condition->type)){SsaLayout L;int parts[SSA_PARTS];ssa_aggregate(F,b->condition,&cur,&L,parts);if(!L.tagged)ssa_bail();tag=parts[0];}
            else{int x=ssa_operand(F,b->condition,&cur);if(SV(x)->type!=ST_REF)ssa_bail();SsaAddr h={x,-1,1,SM_FIELD,0};tag=ssa_mk_load(&h,type_i64,cur);}
            at=cur;
            for(int j=0;j<b->cases.n;j++){
                BackendCase *choice=b->cases.v[j];int next=ssa_block();
                int same=ssa_binary(T_EQ,type_bool,type_i64,tag,ssa_const(ST_INT,(uint64_t)(int64_t)choice->tag),NULL,at);
                ssa_branch(at,same,F->map[choice->target],next);ssa_start(next);at=next;
            }
            SB(at)->term=SJ_TRAP;SB(at)->reason=10;SB(at)->site=b->site;break;
        }
        default:ssa_bail();
        }
    }
}
/* ---- clean-up passes ---- */
static int ssa_resolve(int v){
    if(v<0)return v;int r=v;while(SV(r)->replaced>=0)r=SV(r)->replaced;
    while(SV(v)->replaced>=0){int next=SV(v)->replaced;SV(v)->replaced=r;v=next;}
    return r;
}
static bool ssa_traps(SsaValue *v){
    uint64_t bits;
    if(v->kind==SV_NULLCHK||v->kind==SV_BOUNDCHK)return true;
    if(v->kind!=SV_BIN||floating(v->aty))return false;
    if(v->op=='/'||v->op=='%')return !ssa_is_const(v->b,&bits)||!bits;
    if(v->op==T_SHL||v->op==T_SHR)return !ssa_is_const(v->b,&bits)||bits>(uint64_t)ssa_shift_limit(v->ty);
    return false;
}
static bool ssa_calls(SsaValue *v){return v->kind==SV_CALL||v->kind==SV_PRINT||v->kind==SV_DROP||v->kind==SV_ALLOC||v->kind==SV_RTALLOC||v->kind==SV_RT;}
static bool ssa_pure(SsaValue *v){return !ssa_calls(v)&&v->kind!=SV_STORE&&v->kind!=SV_PART&&!ssa_traps(v);}
static bool ssa_arith(SsaValue *v){return (v->kind==SV_FRAME||v->kind==SV_STRLEN||v->kind==SV_STREQ||v->kind==SV_BIN||v->kind==SV_NEG||v->kind==SV_NOT||v->kind==SV_LNOT||v->kind==SV_CAST||v->kind==SV_PTRADD||v->kind==SV_ADDR||v->kind==SV_BITS)&&!ssa_traps(v);}
static void ssa_operands(SsaValue *v,IntVec *out){
    out->n=0;if(v->a>=0)ipush(out,v->a);if(v->b>=0)ipush(out,v->b);for(int i=0;i<v->nargs;i++)ipush(out,v->args[i]);
}
static void ssa_seal_all(void){
    /* Reachability first: unreachable predecessors never contribute operands. */
    IntVec work={0};SB(S->entry)->reachable=true;ipush(&work,S->entry);
    while(work.n){int b=work.v[--work.n];for(int i=0;i<SB(b)->nsucc;i++){int s=SB(b)->succ[i];if(!SB(s)->reachable){SB(s)->reachable=true;ipush(&work,s);}}}
    free(work.v);
    for(int i=0;i<S->blocks.n;i++){SsaBlock *b=SB(i);int n=0;for(int j=0;j<b->preds.n;j++)if(SB(b->preds.v[j])->reachable)b->preds.v[n++]=b->preds.v[j];b->preds.n=n;}
    for(int i=0;i<S->blocks.n;i++){
        SsaBlock *b=SB(i);if(!b->reachable)continue;
        for(int k=0;k<b->incomplete_phi.n;k++)ssa_phi_operands(b->incomplete_var.v[k],b->incomplete_phi.v[k]);
        b->sealed=true;
    }
}
static void ssa_resolve_operands(void){
    for(int i=0;i<S->values.n;i++){
        SsaValue *v=SV(i);v->a=ssa_resolve(v->a);v->b=ssa_resolve(v->b);for(int k=0;k<v->nargs;k++)v->args[k]=ssa_resolve(v->args[k]);
    }
    for(int i=0;i<S->blocks.n;i++){SsaBlock *b=SB(i);b->cond=ssa_resolve(b->cond);b->ret=ssa_resolve(b->ret);for(int q=0;q<7;q++)b->xret[q]=ssa_resolve(b->xret[q]);}
}
static void ssa_compact(void){
    for(int i=0;i<S->blocks.n;i++){
        SsaBlock *b=SB(i);IntVec *lists[2]={&b->phis,&b->insts};
        for(int l=0;l<2;l++){int n=0;for(int k=0;k<lists[l]->n;k++){SsaValue *v=SV(lists[l]->v[k]);if(!v->dead&&v->replaced<0)lists[l]->v[n++]=lists[l]->v[k];}lists[l]->n=n;}
    }
}
static void ssa_simplify(void){
    bool changed=true;
    while(changed){
        changed=false;
        for(int i=0;i<S->values.n;i++){
            SsaValue *v=SV(i);if(v->kind!=SV_PHI||v->replaced>=0||v->dead||!SB(v->block)->reachable)continue;
            int same=-1;bool trivial=true;
            for(int k=0;k<v->nargs;k++){int a=ssa_resolve(v->args[k]);if(a==i||a==same)continue;if(same>=0){trivial=false;break;}same=a;}
            if(!trivial)continue;
            v->replaced=same>=0?same:ssa_const(v->type,0);changed=true;
        }
    }
    ssa_resolve_operands();ssa_compact();
}
/* ---- dominators (Cooper, Harvey, Kennedy) over the reachable blocks ---- */
static int *ssa_rpo,ssa_nrpo;
static void ssa_dominators(void){
    int nb=S->blocks.n;free(ssa_rpo);ssa_rpo=mem((size_t)nb*sizeof(int));ssa_nrpo=0;
    int *stack=mem((size_t)nb*sizeof(int)),*next=mem((size_t)nb*sizeof(int)),*post=mem((size_t)nb*sizeof(int));char *seen=mem((size_t)nb);int sp=0,np=0;
    for(int i=0;i<nb;i++){SB(i)->rpo=-1;SB(i)->idom=-1;}
    stack[sp++]=S->entry;seen[S->entry]=1;
    while(sp){
        int b=stack[sp-1];SsaBlock *x=SB(b);
        if(next[b]<x->nsucc){int s=x->succ[next[b]++];if(!seen[s]){seen[s]=1;stack[sp++]=s;}}
        else{post[np++]=b;sp--;}
    }
    for(int i=0;i<np;i++){ssa_rpo[i]=post[np-1-i];SB(ssa_rpo[i])->rpo=i;}
    ssa_nrpo=np;free(stack);free(next);free(post);free(seen);
    SB(S->entry)->idom=S->entry;bool changed=true;
    while(changed){
        changed=false;
        for(int r=1;r<ssa_nrpo;r++){
            int b=ssa_rpo[r],best=-1;SsaBlock *x=SB(b);
            for(int p=0;p<x->preds.n;p++){
                int a=x->preds.v[p];if(SB(a)->idom<0)continue;
                if(best<0){best=a;continue;}
                int u=a,w=best;
                while(u!=w){while(SB(u)->rpo>SB(w)->rpo)u=SB(u)->idom;while(SB(w)->rpo>SB(u)->rpo)w=SB(w)->idom;}
                best=u;
            }
            if(best>=0&&x->idom!=best){x->idom=best;changed=true;}
        }
    }
}
static bool ssa_dominates(int a,int b){
    for(;;){if(a==b)return true;int d=SB(b)->idom;if(d<0||d==b)return false;b=d;}
}
static bool ssa_same_type(Type a,Type b){return a.kind==b.kind&&a.depth==b.depth;}
/* Dominator-based value numbering: a pure value or a check equal to one in a
 * dominating position is replaced by it (a check is simply dropped). */
static void ssa_gvn(void){
    enum {H=4096};IntVec *table=mem(H*sizeof(IntVec));
    for(int r=0;r<ssa_nrpo;r++){
        int bid=ssa_rpo[r];SsaBlock *b=SB(bid);
        for(int k=0;k<b->insts.n;k++){
            int id=b->insts.v[k];SsaValue *x=SV(id);
            if(x->dead||x->replaced>=0)continue;
            if(!(x->kind==SV_FRAME||x->kind==SV_STRLEN||x->kind==SV_STREQ||x->kind==SV_BIN||x->kind==SV_NEG||x->kind==SV_NOT||x->kind==SV_LNOT||x->kind==SV_CAST||x->kind==SV_PTRADD||x->kind==SV_BITS||x->kind==SV_NULLCHK||x->kind==SV_BOUNDCHK))continue;
            int a=ssa_resolve(x->a),c=ssa_resolve(x->b);
            if(x->kind==SV_NULLCHK&&(SV(a)->nonnull||(SV(a)->kind==SV_CONST&&SV(a)->imm))){x->dead=true;continue;}
            /* Constants that only became known after phi removal. */
            uint64_t ka,kc,folded;bool consts=a>=0&&c>=0&&ssa_is_const(a,&ka)&&ssa_is_const(c,&kc);
            if(consts&&x->kind==SV_BOUNDCHK&&ka<kc){x->dead=true;continue;}
            if(consts&&x->kind==SV_BIN&&!ssa_f32(x->aty)&&(SV(a)->type==ST_INT||SV(a)->type==ST_BOOL)&&ssa_fold(x->op,ssa_compare(x->op)?x->aty:x->ty,ka,kc,&folded)){x->replaced=ssa_const(x->type,folded);continue;}
            unsigned h=((unsigned)x->kind*131u+(unsigned)x->op*31u+(unsigned)(a+1)*7u+(unsigned)(c+1)*13u+(unsigned)x->imm)%H;
            int found=-1;
            for(int i=0;i<table[h].n&&found<0;i++){
                int y=table[h].v[i];SsaValue *z=SV(y);
                if(z->kind==x->kind&&z->op==x->op&&z->type==x->type&&ssa_same_type(z->ty,x->ty)&&ssa_same_type(z->aty,x->aty)&&ssa_resolve(z->a)==a&&ssa_resolve(z->b)==c&&z->imm==x->imm&&ssa_dominates(z->block,bid))found=y;
            }
            if(found>=0){if(x->kind==SV_NULLCHK||x->kind==SV_BOUNDCHK)x->dead=true;else x->replaced=found;continue;}
            ipush(&table[h],id);
        }
    }
    for(int i=0;i<H;i++)free(table[i].v);free(table);
}
/* Load forwarding: inside a block (and into a successor whose only
 * predecessor it is) a load of an address read or written before, with no
 * possibly aliasing store or call in between, reuses that value. */
typedef struct {int base,index,scale,mem,value,size;int32_t disp;Type ty;} SsaAvail;
typedef struct {SsaAvail *v;int n,cap;} SsaAvailVec;
static void ssa_avail_push(SsaAvailVec *a,SsaAvail x){
    if(a->n==a->cap){a->cap=a->cap?a->cap*2:8;a->v=realloc(a->v,(size_t)a->cap*sizeof(*a->v));if(!a->v)fatal("memória insuficiente");}
    a->v[a->n++]=x;
}
static bool ssa_overlaps(int smem,int32_t sd,int ss,int lmem,int32_t ld,int ls){
    if(smem==SM_RAW||lmem==SM_RAW)return true;
    if(smem!=lmem)return false;
    if(smem==SM_ELEM)return true;
    return sd<ld+ls&&ld<sd+ss;
}
static int ssa_access_size(SsaValue *v){return value_size(v->ty);}
/* Freeing a raw buffer runs no user code and writes no live memory. */
static bool ssa_plain_drop(SsaValue *v){return v->kind==SV_DROP&&v->ty.depth>0&&!closure_type(v->ty)&&!equal_type(v->ty,type_file);}
static bool ssa_clobbers_all(SsaValue *v){return v->kind==SV_CALL||v->kind==SV_RT||(v->kind==SV_DROP&&!ssa_plain_drop(v));}
static void ssa_forward_loads(void){
    int nb=S->blocks.n;SsaAvailVec *ends=mem((size_t)nb*sizeof(*ends));char *done=mem((size_t)nb);
    for(int r=0;r<ssa_nrpo;r++){
        int bid=ssa_rpo[r];SsaBlock *b=SB(bid);SsaAvailVec cur={0};
        if(b->preds.n==1&&done[b->preds.v[0]]){SsaAvailVec *p=&ends[b->preds.v[0]];for(int i=0;i<p->n;i++)ssa_avail_push(&cur,p->v[i]);}
        for(int k=0;k<b->insts.n;k++){
            int id=b->insts.v[k];SsaValue *x=SV(id);if(x->dead||x->replaced>=0)continue;
            if(x->kind==SV_LOAD||x->kind==SV_STORE){
                int base=ssa_resolve(x->a),index=ssa_resolve(x->b);int32_t disp=(int32_t)x->imm;int size=ssa_access_size(x);
                if(x->kind==SV_LOAD){
                    int found=-1;
                    for(int i=0;i<cur.n&&found<0;i++){SsaAvail *e=&cur.v[i];if(e->base==base&&e->index==index&&e->scale==x->scale&&e->disp==disp&&e->mem==x->mem&&ssa_same_type(e->ty,x->ty))found=ssa_resolve(e->value);}
                    if(found>=0&&SV(found)->type==x->type){x->replaced=found;continue;}
                    SsaAvail e={base,index,x->scale,x->mem,id,size,disp,x->ty};ssa_avail_push(&cur,e);
                }else{
                    int n=0;for(int i=0;i<cur.n;i++)if(!ssa_overlaps(x->mem,disp,size,cur.v[i].mem,cur.v[i].disp,cur.v[i].size))cur.v[n++]=cur.v[i];cur.n=n;
                    SsaAvail e={base,index,x->scale,x->mem,x->args[0],size,disp,x->ty};ssa_avail_push(&cur,e);
                }
            }else if(ssa_clobbers_all(x))cur.n=0;
        }
        ends[bid]=cur;done[bid]=1;
    }
    for(int i=0;i<nb;i++)free(ends[i].v);free(ends);free(done);
}
/* ---- loop-invariant code motion ---- */
static bool ssa_nonnull_at(int value,int block){
    if(SV(value)->nonnull)return true;
    for(int i=0;i<S->values.n;i++){
        SsaValue *c=SV(i);
        if(c->kind==SV_NULLCHK&&!c->dead&&c->replaced<0&&c->block>=0&&SB(c->block)->rpo>=0&&ssa_resolve(c->a)==value&&ssa_dominates(c->block,block))return true;
    }
    return false;
}
static bool ssa_outside(int v,const char *in){return v<0||SV(v)->block<0||!in[SV(v)->block];}
static void ssa_hoist(int id,int to){
    SsaValue *v=SV(id);SsaBlock *from=SB(v->block);
    int n=0;for(int k=0;k<from->insts.n;k++)if(from->insts.v[k]!=id)from->insts.v[n++]=from->insts.v[k];from->insts.n=n;
    ipush(&SB(to)->insts,id);v->block=to;
}
typedef struct {int header;IntVec body;} SsaLoop;
/* Natural loops (header + body in reverse postorder), innermost first. */
static int ssa_find_loops(SsaLoop **out){
    int nb=S->blocks.n;char *in=mem((size_t)nb);SsaLoop *loops=NULL;int nloops=0;
    for(int r=0;r<ssa_nrpo;r++){
        int h=ssa_rpo[r];SsaBlock *hb=SB(h);IntVec work={0},body={0};
        memset(in,0,(size_t)nb);in[h]=1;ipush(&body,h);
        for(int p=0;p<hb->preds.n;p++){int t=hb->preds.v[p];if(ssa_dominates(h,t)&&!in[t]){in[t]=1;ipush(&body,t);ipush(&work,t);}}
        if(body.n==1){bool self_loop=false;for(int p=0;p<hb->preds.n;p++)if(hb->preds.v[p]==h)self_loop=true;if(!self_loop){free(body.v);continue;}}
        while(work.n){int b=work.v[--work.n];SsaBlock *x=SB(b);for(int p=0;p<x->preds.n;p++){int q=x->preds.v[p];if(!in[q]){in[q]=1;ipush(&body,q);ipush(&work,q);}}}
        free(work.v);
        /* Body in reverse postorder, so operands are visited before their uses. */
        for(int i=1;i<body.n;i++){int x=body.v[i],j=i-1;while(j>=0&&SB(body.v[j])->rpo>SB(x)->rpo){body.v[j+1]=body.v[j];j--;}body.v[j+1]=x;}
        loops=realloc(loops,(size_t)(nloops+1)*sizeof(*loops));loops[nloops].header=h;loops[nloops].body=body;nloops++;
    }
    for(int i=1;i<nloops;i++){SsaLoop x=loops[i];int j=i-1;while(j>=0&&loops[j].body.n>x.body.n){loops[j+1]=loops[j];j--;}loops[j+1]=x;}
    free(in);*out=loops;return nloops;
}
static void ssa_free_loops(SsaLoop *loops,int n){for(int l=0;l<n;l++)free(loops[l].body.v);free(loops);}
static void ssa_licm(void){
    int nb=S->blocks.n;char *in=mem((size_t)nb);SsaLoop *loops=NULL;int nloops=ssa_find_loops(&loops);
    for(int l=0;l<nloops;l++){
        SsaLoop *L=&loops[l];int h=L->header,pre=-1,outside=0;
        memset(in,0,(size_t)nb);for(int i=0;i<L->body.n;i++)in[L->body.v[i]]=1;
        for(int p=0;p<SB(h)->preds.n;p++){int q=SB(h)->preds.v[p];if(!in[q]){outside++;pre=q;}}
        if(outside!=1||SB(pre)->nsucc!=1)continue;
        bool calls=false,raw=false,elem=false;IntVec fields={0};
        for(int i=0;i<L->body.n;i++){
            SsaBlock *b=SB(L->body.v[i]);
            for(int k=0;k<b->insts.n;k++){
                SsaValue *v=SV(b->insts.v[k]);
                if(ssa_clobbers_all(v))calls=true;
                else if(v->kind==SV_STORE){if(v->mem==SM_RAW)raw=true;else if(v->mem==SM_ELEM)elem=true;else{ipush(&fields,(int)(int32_t)v->imm);ipush(&fields,ssa_access_size(v));}}
            }
        }
        bool changed=true;
        while(changed){
            changed=false;
            for(int i=0;i<L->body.n;i++){
                int bid=L->body.v[i];SsaBlock *b=SB(bid);
                for(int k=0;k<b->insts.n;){
                    int id=b->insts.v[k];SsaValue *v=SV(id);bool hoist=false;
                    if(ssa_outside(v->a,in)&&ssa_outside(v->b,in)&&!v->nargs){
                        if(ssa_arith(v))hoist=true;
                        else if(v->kind==SV_LOAD&&v->b<0&&!calls&&!raw){
                            bool clean=true;int32_t disp=(int32_t)v->imm;int size=ssa_access_size(v);
                            if(v->mem==SM_RAW)clean=!elem&&!fields.n;
                            else if(v->mem==SM_ELEM)clean=!elem;
                            else for(int f=0;f<fields.n;f+=2)if(ssa_overlaps(SM_FIELD,fields.v[f],fields.v[f+1],SM_FIELD,disp,size))clean=false;
                            if(clean){
                                bool known=ssa_nonnull_at(v->a,pre);
                                if(known||v->mem==SM_FIELD){hoist=true;v->guard=!known;}
                            }
                        }else if((v->kind==SV_NULLCHK||v->kind==SV_BOUNDCHK)&&bid==h){
                            bool quiet=true;for(int q=0;q<k;q++){SsaValue *w=SV(b->insts.v[q]);if(!(w->kind==SV_LOAD||ssa_arith(w)))quiet=false;}
                            hoist=quiet;
                        }
                    }
                    if(hoist){ssa_hoist(id,pre);changed=true;}else k++;
                }
            }
        }
        free(fields.v);
    }
    for(int l=0;l<nloops;l++)free(loops[l].body.v);free(loops);free(in);
}
/* ---- scalar promotion of object fields in loops ----
 * A field written in a loop (same base, defined outside, known non-null),
 * when nothing else in the loop may read or write it (no calls, raw
 * pointer accesses or other bases at an overlapping offset), lives in an
 * SSA value: one load before the loop, phis inside, a store on each exit. */
static int ssa_exit_block(int from,int to){
    int mid=ssa_block();SsaBlock *m=SB(mid);m->reachable=m->sealed=true;m->term=SJ_JUMP;m->succ[0]=to;m->nsucc=1;ipush(&m->preds,from);
    SsaBlock *t=SB(to);for(int j=0;j<t->preds.n;j++)if(t->preds.v[j]==from){t->preds.v[j]=mid;break;}
    SsaBlock *f=SB(from);for(int k=0;k<f->nsucc;k++)if(f->succ[k]==to){f->succ[k]=mid;break;}
    int at=-1;for(int j=0;j<S->order.n;j++)if(S->order.v[j]==from){at=j;break;}
    ipush(&S->order,0);for(int j=S->order.n-1;j>at+1;j--)S->order.v[j]=S->order.v[j-1];S->order.v[at+1]=mid;
    return mid;
}
static bool ssa_field_access(SsaValue *v){return (v->kind==SV_LOAD||v->kind==SV_STORE)&&v->mem==SM_FIELD&&!v->dead&&v->replaced<0;}
static bool ssa_promote_loop(SsaLoop *L,char *in){
    int h=L->header,pre=-1,outside=0;
    for(int p=0;p<SB(h)->preds.n;p++){int q=SB(h)->preds.v[p];if(!in[q]){outside++;pre=q;}}
    if(outside!=1||SB(pre)->nsucc!=1)return false;
    for(int i=0;i<L->body.n;i++){
        SsaBlock *b=SB(L->body.v[i]);
        for(int k=0;k<b->insts.n;k++){
            SsaValue *v=SV(b->insts.v[k]);if(v->dead||v->replaced>=0)continue;
            if(ssa_clobbers_all(v)||((v->kind==SV_LOAD||v->kind==SV_STORE)&&v->mem==SM_RAW))return false;
        }
    }
    bool any=false;
    for(int i=0;i<L->body.n;i++){
        SsaBlock *sb=SB(L->body.v[i]);
        for(int k=0;k<sb->insts.n;k++){
            SsaValue *c=SV(sb->insts.v[k]);
            if(c->kind!=SV_STORE||!ssa_field_access(c)||c->b>=0)continue;
            int base=ssa_resolve(c->a),disp=(int)(int32_t)c->imm,size=ssa_access_size(c);Type ty=c->ty;
            if(size!=8||!ssa_outside(base,in)||!ssa_nonnull_at(base,pre))continue;
            /* Every overlapping field access in the loop is exactly this one. */
            bool ok=true;
            for(int j=0;j<L->body.n&&ok;j++){
                SsaBlock *b=SB(L->body.v[j]);
                for(int q=0;q<b->insts.n&&ok;q++){
                    SsaValue *v=SV(b->insts.v[q]);if(!ssa_field_access(v))continue;
                    int32_t d=(int32_t)v->imm;int sz=ssa_access_size(v);
                    if(!ssa_overlaps(SM_FIELD,disp,size,SM_FIELD,d,sz))continue;
                    if(ssa_resolve(v->a)!=base||v->b>=0||d!=disp||sz!=size||!ssa_same_type(v->ty,ty))ok=false;
                    if(ok&&v->kind==SV_STORE&&SV(ssa_resolve(v->args[0]))->type!=ssa_type_of(ty))ok=false;
                }
            }
            if(!ok)continue;
            int type=ssa_type_of(ty),nb=S->blocks.n;
            SsaAddr ad={base,-1,1,SM_FIELD,disp};int init=ssa_mk_load(&ad,ty,pre);
            int *entry=mem((size_t)nb*sizeof(int)),*exit=mem((size_t)nb*sizeof(int));IntVec phis={0};
            for(int j=0;j<L->body.n;j++){
                int bid=L->body.v[j];SsaBlock *b=SB(bid);int current;
                if(b->preds.n==1&&bid!=h)current=exit[b->preds.v[0]];
                else{current=ssa_new(SV_PHI,type,bid);SV(current)->ty=ty;ipush(&phis,current);}
                entry[bid]=current;
                for(int q=0;q<b->insts.n;q++){
                    int id=b->insts.v[q];SsaValue *v=SV(id);if(!ssa_field_access(v)||ssa_resolve(v->a)!=base||(int32_t)v->imm!=disp)continue;
                    if(v->kind==SV_LOAD)v->replaced=current;else{current=ssa_resolve(v->args[0]);v->dead=true;}
                }
                exit[bid]=current;
            }
            for(int j=0;j<phis.n;j++){
                SsaValue *phi=SV(phis.v[j]);SsaBlock *b=SB(phi->block);int n=b->preds.n;
                phi->args=mem((size_t)(n?n:1)*sizeof(int));phi->nargs=n;
                for(int q=0;q<n;q++){int p=b->preds.v[q];phi->args[q]=in[p]?exit[p]:init;}
            }
            /* Write back on every edge that leaves the loop. */
            int count=L->body.n;
            for(int j=0;j<count;j++){
                int bid=L->body.v[j];
                for(int k=0;k<SB(bid)->nsucc;k++){
                    int t=SB(bid)->succ[k];if(t<nb&&in[t])continue;
                    /* A failed check ends the program: nothing to write back. */
                    if(SB(t)->term==SJ_TRAP&&!SB(t)->insts.n)continue;
                    if(SB(t)->preds.n==1){
                        ssa_mk_store(&ad,ty,exit[bid],t);IntVec *list=&SB(t)->insts;int last=list->v[list->n-1];
                        for(int q=list->n-1;q>0;q--)list->v[q]=list->v[q-1];list->v[0]=last;
                    }else{int mid=ssa_exit_block(bid,t);ssa_mk_store(&ad,ty,exit[bid],mid);}
                }
            }
            free(entry);free(exit);free(phis.v);any=true;
            break;   /* the loop changed: find loops again */
        }
        if(any)break;
    }
    return any;
}
static void ssa_promote(void){
    for(int round=0;round<64;round++){
        ssa_dominators();
        SsaLoop *loops=NULL;int n=ssa_find_loops(&loops),nb=S->blocks.n;char *in=mem((size_t)nb);bool changed=false;
        for(int l=0;l<n&&!changed;l++){
            memset(in,0,(size_t)nb);for(int i=0;i<loops[l].body.n;i++)in[loops[l].body.v[i]]=1;
            changed=ssa_promote_loop(&loops[l],in);
        }
        free(in);ssa_free_loops(loops,n);
        if(!changed)break;
        ssa_resolve_operands();ssa_compact();
    }
    ssa_simplify();
}
/* ---- bounds checks proven by a dominating `i < n` with 0 <= i ---- */
static int ssa_true_edge_bound(int block,int value){
    /* n such that block only runs after `value < n` was true (signed). */
    for(int c=block;;){
        int p=SB(c)->idom;if(p<0||p==c)return -1;
        SsaBlock *pb=SB(p);
        if(pb->term==SJ_BRANCH&&pb->succ[0]==c&&SB(c)->preds.n==1&&pb->cond>=0){
            SsaValue *k=SV(ssa_resolve(pb->cond));
            if(k->kind==SV_BIN&&k->op=='<'&&k->aty.kind==TY_I64&&!k->aty.depth&&ssa_resolve(k->a)==value)return ssa_resolve(k->b);
        }
        c=p;
    }
}
static bool ssa_nonneg(int v,char *visiting){
    v=ssa_resolve(v);SsaValue *x=SV(v);
    if(x->kind==SV_CONST)return (int64_t)x->imm>=0;
    if(x->kind==SV_PHI){
        if(visiting[v])return true;
        visiting[v]=1;bool ok=true;for(int i=0;i<x->nargs&&ok;i++)ok=ssa_nonneg(x->args[i],visiting);visiting[v]=0;return ok;
    }
    if(x->kind==SV_BIN&&x->op=='+'&&x->ty.kind==TY_I64&&!x->ty.depth&&x->block>=0){
        uint64_t one;int a=ssa_resolve(x->a);
        /* a + 1 cannot overflow where a < n held. */
        if(ssa_is_const(ssa_resolve(x->b),&one)&&one==1&&ssa_true_edge_bound(x->block,a)>=0)return ssa_nonneg(a,visiting);
    }
    return false;
}
static void ssa_bounds(void){
    char *visiting=mem((size_t)S->values.n+1);
    for(int r=0;r<ssa_nrpo;r++){
        SsaBlock *b=SB(ssa_rpo[r]);
        for(int k=0;k<b->insts.n;k++){
            SsaValue *x=SV(b->insts.v[k]);if(x->kind!=SV_BOUNDCHK||x->dead||x->replaced>=0)continue;
            int i=ssa_resolve(x->a),n=ssa_resolve(x->b);
            if(ssa_true_edge_bound(x->block,i)==n&&ssa_nonneg(i,visiting))x->dead=true;
        }
    }
    free(visiting);
}
/* An access through a pointer that is a fresh `alloc<T>(n)` (known only once
 * the phis of locals are simplified) touches that buffer, not object fields. */
static void ssa_fresh_buffers(void){
    for(int i=0;i<S->values.n;i++){
        SsaValue *v=SV(i);
        if((v->kind==SV_LOAD||v->kind==SV_STORE)&&v->mem==SM_RAW&&!v->dead&&v->replaced<0&&SV(ssa_resolve(v->a))->kind==SV_RTALLOC)v->mem=SM_ELEM;
    }
}
/* ---- range checks hoisted out of counted loops ----
 * In `while (j < n) { ... a[base + j] ... j += 1; }` whose only exit is the
 * header and whose only possible failures are such checks, the checks on
 * every j in [j0, n) are the checks of the first and the last index: they
 * run once before the loop (lows first, then highs, in program order). */
static int ssa_counted_index(int idx,int j,const char *in){
    /* The loop-invariant base of idx == base + j (or -1 when idx == j). */
    idx=ssa_resolve(idx);if(idx==j)return -1;
    SsaValue *x=SV(idx);if(x->kind!=SV_BIN||x->op!='+'||x->ty.kind!=TY_I64||x->ty.depth)return -2;
    int a=ssa_resolve(x->a),b=ssa_resolve(x->b);
    if(a==j&&ssa_outside(b,in))return b;
    if(b==j&&ssa_outside(a,in))return a;
    return -2;
}
static void ssa_hoist_ranges(void){
    ssa_dominators();
    SsaLoop *loops=NULL;int nloops=ssa_find_loops(&loops),nb=S->blocks.n;char *in=mem((size_t)nb);
    for(int l=0;l<nloops;l++){
        SsaLoop *L=&loops[l];int h=L->header,pre=-1,outside=0,latch=-1,latches=0;
        memset(in,0,(size_t)nb);for(int i=0;i<L->body.n;i++)in[L->body.v[i]]=1;
        SsaBlock *hb=SB(h);
        for(int p=0;p<hb->preds.n;p++){int q=hb->preds.v[p];if(!in[q]){outside++;pre=q;}else{latches++;latch=q;}}
        if(outside!=1||latches!=1||SB(pre)->nsucc!=1||hb->term!=SJ_BRANCH||!in[hb->succ[0]]||in[hb->succ[1]])continue;
        SsaValue *c=SV(ssa_resolve(hb->cond));
        if(c->kind!=SV_BIN||c->op!='<'||c->aty.kind!=TY_I64||c->aty.depth)continue;
        int j=ssa_resolve(c->a),n=ssa_resolve(c->b);SsaValue *phi=SV(j);
        if(phi->kind!=SV_PHI||phi->block!=h||phi->nargs!=2||!ssa_outside(n,in))continue;
        int j0=-1,step=-1;for(int p=0;p<2;p++){if(hb->preds.v[p]==pre)j0=ssa_resolve(phi->args[p]);else step=ssa_resolve(phi->args[p]);}
        uint64_t one;SsaValue *st=SV(step);
        if(j0<0||step<0||st->kind!=SV_BIN||st->op!='+'||ssa_resolve(st->a)!=j||!ssa_is_const(ssa_resolve(st->b),&one)||one!=1||!ssa_outside(j0,in))continue;
        /* Only the header leaves the loop; nothing else can fail or be seen. */
        bool ok=true;IntVec checks={0};
        for(int i=0;i<L->body.n&&ok;i++){
            int bid=L->body.v[i];SsaBlock *b=SB(bid);
            for(int k=0;k<b->nsucc;k++){int t=b->succ[k];if(!in[t]&&!(bid==h&&k==1))ok=false;}
            for(int k=0;k<b->insts.n&&ok;k++){
                int id=b->insts.v[k];SsaValue *v=SV(id);if(v->dead||v->replaced>=0)continue;
                if(ssa_calls(v))ok=false;
                else if(v->kind==SV_NULLCHK){if(!ssa_outside(ssa_resolve(v->a),in))ok=false;}
                else if(v->kind==SV_BOUNDCHK){
                    int base=ssa_counted_index(v->a,j,in);
                    if(base==-2||!ssa_outside(ssa_resolve(v->b),in)||!ssa_dominates(bid,latch))ok=false;else ipush(&checks,id);
                }else if(ssa_traps(v))ok=false;
            }
        }
        if(!ok||!checks.n){free(checks.v);continue;}
        /* pre -> (j0 < n ? C : J), C -> J, J -> header; constants fold the test. */
        uint64_t x0,xn;bool known=ssa_is_const(j0,&x0)&&ssa_is_const(n,&xn)&&(int64_t)x0<(int64_t)xn;
        int C=pre;
        if(!known){
            int J=ssa_block(),Cb=ssa_block();SsaBlock *jb=SB(J),*cb=SB(Cb);jb->reachable=jb->sealed=cb->reachable=cb->sealed=true;
            SB(pre)->nsucc=0;
            int test=ssa_binary('<',type_bool,type_i64,j0,n,NULL,pre);
            SB(pre)->term=SJ_BRANCH;SB(pre)->cond=test;SB(pre)->succ[0]=Cb;SB(pre)->succ[1]=J;SB(pre)->nsucc=2;
            ipush(&cb->preds,pre);cb->term=SJ_JUMP;cb->succ[0]=J;cb->nsucc=1;
            ipush(&jb->preds,pre);ipush(&jb->preds,Cb);jb->term=SJ_JUMP;jb->succ[0]=h;jb->nsucc=1;
            for(int p=0;p<hb->preds.n;p++)if(hb->preds.v[p]==pre)hb->preds.v[p]=J;
            int at=-1;for(int q=0;q<S->order.n;q++)if(S->order.v[q]==pre){at=q;break;}
            ipush(&S->order,0);ipush(&S->order,0);for(int q=S->order.n-1;q>at+2;q--)S->order.v[q]=S->order.v[q-2];
            S->order.v[at+1]=Cb;S->order.v[at+2]=J;
            C=Cb;
        }
        int last=ssa_binary('-',type_i64,type_i64,n,ssa_const(ST_INT,1),NULL,C);
        for(int pass=0;pass<2;pass++)for(int q=0;q<checks.n;q++){
            SsaValue *v=SV(checks.v[q]);int base=ssa_counted_index(v->a,j,in),at=pass?last:j0;
            int idx=base<0?at:ssa_binary('+',type_i64,type_i64,base,at,NULL,C);
            SV(ssa_boundchk(idx,ssa_resolve(v->b),v->site,C))->op=v->op;
        }
        for(int q=0;q<checks.n;q++)SV(checks.v[q])->dead=true;
        free(checks.v);
        /* The CFG changed: the remaining loops are found again next time. */
        if(!known)break;
    }
    free(in);ssa_free_loops(loops,nloops);
}
/* ---- self tail calls, also through an integer `+` (accumulator) ----
 * `return f(a)` and `return x + f(a)` / `return f(a) + x` (64-bit int) in f
 * become a jump back to a header that holds the parameters as phis and an
 * accumulator; every other `return r` returns acc + r. fib keeps one call. */
static void ssa_replace_uses(int from,int to,int skip_phi){
    for(int i=0;i<S->values.n;i++){
        SsaValue *v=SV(i);if(i==skip_phi||v->dead)continue;
        if(v->a==from)v->a=to;if(v->b==from)v->b=to;for(int k=0;k<v->nargs;k++)if(v->args[k]==from)v->args[k]=to;
    }
    for(int i=0;i<S->blocks.n;i++){SsaBlock *b=SB(i);if(b->cond==from)b->cond=to;if(b->ret==from)b->ret=to;for(int q=0;q<7;q++)if(b->xret[q]==from)b->xret[q]=to;}
}
static int ssa_count_uses(int x){
    int n=0;
    for(int i=0;i<S->values.n;i++){SsaValue *v=SV(i);if(v->dead||v->replaced>=0||v->block<0||!SB(v->block)->reachable)continue;if(v->a==x)n++;if(v->b==x)n++;for(int k=0;k<v->nargs;k++)if(v->args[k]==x)n++;}
    for(int i=0;i<S->blocks.n;i++){SsaBlock *b=SB(i);if(!b->reachable)continue;if(b->cond==x)n++;if(b->ret==x)n++;for(int q=0;q<7;q++)if(b->xret[q]==x)n++;}
    return n;
}
static bool ssa_wide_int(Type t){return (t.kind==TY_I64||t.kind==TY_U64)&&!t.depth;}
/* The self call ending block b's return: call id, and the other operand of
 * the `+` in *other (-1 for a plain tail call). */
static int ssa_tail_call(int bid,int *other){
    SsaBlock *b=SB(bid);if(b->term!=SJ_RET||b->ret<0)return -1;
    int r=ssa_resolve(b->ret),call=-1;*other=-1;SsaValue *R=SV(r);
    if(R->kind==SV_CALL)call=r;
    else if(R->kind==SV_BIN&&R->op=='+'&&R->type==ST_INT&&ssa_wide_int(R->ty)&&R->block==bid){
        int a=ssa_resolve(R->a),c=ssa_resolve(R->b);
        int pick[2]={c,a},rest[2]={a,c};
        for(int k=0;k<2&&call<0;k++){SsaValue *x=SV(pick[k]);if(x->kind==SV_CALL&&x->block==bid&&rest[k]!=pick[k]&&ssa_count_uses(pick[k])==1){call=pick[k];*other=rest[k];}}
    }
    if(call<0)return -1;
    SsaValue *x=SV(call);if(x->callee!=S->source||x->mode||x->block!=bid||x->nargs!=S->nparams)return -1;
    /* Nothing observable may follow the call in its block. */
    bool after=false;
    for(int k=0;k<b->insts.n;k++){
        int id=b->insts.v[k];SsaValue *v=SV(id);if(v->dead||v->replaced>=0)continue;
        if(id==call){after=true;continue;}
        if(after&&id!=r&&!ssa_pure(v))return -1;
        if(after&&*other>=0&&ssa_resolve(*other)==id)return -1;
    }
    return call;
}
static void ssa_tail_recursion(void){
    Function *f=S->source;if(f->owner||S->result_type!=ST_INT||!ssa_wide_int(f->result)||S->nparams>6)return;
    int tails=0;
    for(int i=0;i<S->blocks.n;i++){if(!SB(i)->reachable)continue;int other;if(ssa_tail_call(i,&other)>=0)tails++;}
    if(!tails)return;
    for(int p=0;p<S->nparams;p++)if(S->params[p]<0)return;
    /* entry keeps the parameters; header H takes the rest of entry. */
    int e=S->entry,h=ssa_block();SsaBlock *E=SB(e),*H=SB(h);H->reachable=H->sealed=true;
    int n=0;for(int k=0;k<E->insts.n;k++){int id=E->insts.v[k];if(SV(id)->kind==SV_PARAM)E->insts.v[n++]=id;else{ipush(&H->insts,id);SV(id)->block=h;}}E->insts.n=n;
    H->term=E->term;H->cond=E->cond;H->ret=E->ret;for(int q=0;q<7;q++)H->xret[q]=E->xret[q];H->nsucc=E->nsucc;H->site=E->site;H->reason=E->reason;
    for(int k=0;k<E->nsucc;k++){H->succ[k]=E->succ[k];SsaBlock *t=SB(E->succ[k]);for(int q=0;q<t->preds.n;q++)if(t->preds.v[q]==e)t->preds.v[q]=h;}
    E->term=SJ_JUMP;E->nsucc=1;E->succ[0]=h;E->cond=E->ret=-1;for(int q=0;q<7;q++)E->xret[q]=-1;ipush(&H->preds,e);
    {int at=-1;for(int q=0;q<S->order.n;q++)if(S->order.v[q]==e){at=q;break;}ipush(&S->order,0);for(int q=S->order.n-1;q>at+1;q--)S->order.v[q]=S->order.v[q-1];S->order.v[at+1]=h;}
    int phis[6],acc=ssa_new(SV_PHI,ST_INT,h);
    for(int p=0;p<S->nparams;p++){int x=S->params[p];phis[p]=ssa_new(SV_PHI,SV(x)->type,h);SV(phis[p])->ty=SV(x)->ty;}
    for(int p=0;p<S->nparams;p++)ssa_replace_uses(S->params[p],phis[p],-1);
    IntVec accs={0},args[6]={{0}};ipush(&accs,ssa_const(ST_INT,0));for(int p=0;p<S->nparams;p++)ipush(&args[p],S->params[p]);
    int count=S->blocks.n;
    for(int i=0;i<count;i++){
        SsaBlock *b=SB(i);if(!b->reachable||i==e||b->term!=SJ_RET)continue;
        int other,call=ssa_tail_call(i,&other);
        if(call>=0){
            SsaValue *x=SV(call);
            int next=other<0?acc:ssa_binary('+',type_i64,type_i64,acc,ssa_resolve(other),NULL,i);
            for(int p=0;p<S->nparams;p++)ipush(&args[p],ssa_resolve(x->args[p]));
            ipush(&accs,next);
            x->dead=true;if(ssa_resolve(b->ret)!=call)SV(ssa_resolve(b->ret))->dead=true;
            b->term=SJ_JUMP;b->ret=-1;b->nsucc=1;b->succ[0]=h;ipush(&H->preds,i);
        }else if(b->ret>=0){
            int sum=ssa_binary('+',type_i64,type_i64,acc,ssa_resolve(b->ret),NULL,i);b->ret=sum;
        }
    }
    SsaValue *A=SV(acc);A->ty=type_i64;A->nargs=accs.n;A->args=accs.v;
    for(int p=0;p<S->nparams;p++){SsaValue *q=SV(phis[p]);q->nargs=args[p].n;q->args=args[p].v;}
    bool calls=false;for(int i=0;i<S->values.n&&!calls;i++){SsaValue *v=SV(i);if(!v->dead&&v->replaced<0&&v->block>=0&&SB(v->block)->reachable&&ssa_calls(v))calls=true;}
    if(!calls)S->leaf=true;
}
static void ssa_optimize(void){
    ssa_fresh_buffers();
    ssa_tail_recursion();ssa_compact();
    ssa_dominators();
    ssa_gvn();ssa_resolve_operands();ssa_compact();
    ssa_forward_loads();ssa_resolve_operands();ssa_compact();
    ssa_promote();ssa_dominators();ssa_gvn();ssa_resolve_operands();ssa_compact();ssa_bounds();ssa_compact();
    ssa_licm();
    for(int round=0;round<8;round++){int blocks=S->blocks.n;ssa_hoist_ranges();if(S->blocks.n==blocks)break;}
    ssa_compact();
}
static void ssa_finish(void){
    /* Dead code: pure values without uses, iterated through their operands. */
    for(int i=0;i<S->values.n;i++)SV(i)->uses=0;
    IntVec ops={0};
    for(int i=0;i<S->blocks.n;i++){
        SsaBlock *b=SB(i);if(!b->reachable)continue;
        IntVec *lists[2]={&b->phis,&b->insts};
        for(int l=0;l<2;l++)for(int k=0;k<lists[l]->n;k++){ssa_operands(SV(lists[l]->v[k]),&ops);for(int j=0;j<ops.n;j++)SV(ops.v[j])->uses++;}
        if(b->cond>=0)SV(b->cond)->uses++;if(b->ret>=0)SV(b->ret)->uses++;for(int q=0;q<7;q++)if(b->xret[q]>=0)SV(b->xret[q])->uses++;
    }
    IntVec work={0};
    for(int i=0;i<S->values.n;i++){SsaValue *v=SV(i);if(v->block>=0&&SB(v->block)->reachable&&v->replaced<0&&!v->dead&&!v->uses&&ssa_pure(v))ipush(&work,i);}
    while(work.n){
        int id=work.v[--work.n];SsaValue *v=SV(id);if(v->dead)continue;v->dead=true;
        ssa_operands(v,&ops);for(int j=0;j<ops.n;j++){SsaValue *o=SV(ops.v[j]);if(--o->uses==0&&o->block>=0&&ssa_pure(o)&&!o->dead)ipush(&work,ops.v[j]);}
    }
    free(work.v);free(ops.v);
    ssa_compact();
    /* Split critical edges so phi moves always sit at the end of a jump. */
    int count=S->blocks.n;
    for(int i=0;i<count;i++){
        SsaBlock *b=SB(i);if(!b->reachable||b->nsucc!=2)continue;
        for(int k=0;k<2;k++){
            int s=SB(i)->succ[k];if(SB(s)->preds.n<2||!SB(s)->phis.n)continue;
            int mid=ssa_block();SsaBlock *m=SB(mid);m->reachable=m->sealed=true;m->term=SJ_JUMP;m->succ[0]=s;m->nsucc=1;ipush(&m->preds,i);
            SsaBlock *t=SB(s);for(int j=0;j<t->preds.n;j++)if(t->preds.v[j]==i){t->preds.v[j]=mid;break;}
            SB(i)->succ[k]=mid;
            /* Place the trampoline right after its predecessor. */
            int at=-1;for(int j=0;j<S->order.n;j++)if(S->order.v[j]==i){at=j;break;}
            ipush(&S->order,0);for(int j=S->order.n-1;j>at+1;j--)S->order.v[j]=S->order.v[j-1];S->order.v[at+1]=mid;
        }
    }
    int n=0;for(int j=0;j<S->order.n;j++)if(SB(S->order.v[j])->reachable)S->order.v[n++]=S->order.v[j];S->order.n=n;
}
static int ssa_count_live(void){
    int count=0;for(int j=0;j<S->order.n;j++){SsaBlock *b=SB(S->order.v[j]);count+=b->phis.n+b->insts.n+1;}return count;
}
static SsaFunction *ssa_build(Function *f,bool inlining){
    int count=f->params.n+(f->owner?1:0);volatile bool aggregate=false;
    for(int i=0;i<f->params.n;i++){Type t=((Var*)f->params.v[i])->ty;if(ssa_agg(t))aggregate=true;}
    if(ssa_value_result(f))aggregate=true;
    if(f->foreign||f->callback||(count>6&&!aggregate)||(aggregate&&f->owner&&f->owner->value))return NULL;
    SsaFunction *volatile g=mem(sizeof(*g));SsaFunction *volatile outer=S;S=g;g->source=f;g->leaf=true;
    ssa_inlining=inlining;ssa_inline_budget=400;
    if(ssa_setjmp(ssa_escape)){S=outer;if(!inlining&&getenv("ASSIS_SSA_WHY")){if(ssa_bail_kind>=0)fprintf(stderr,"ssa: %s fica no gerador acumulador (ssa.h:%d bv%d)\n",f->t->text,ssa_bail_line,ssa_bail_kind);else fprintf(stderr,"ssa: %s fica no gerador acumulador (ssa.h:%d)\n",f->t->text,ssa_bail_line);}ssa_bail_kind=-1;return NULL;}
    bool value_result=ssa_value_result(f);
    g->result_type=value_result?ST_VOID:ssa_type_of(f->result);
    if(!value_result&&inline_type(f->result))ssa_bail();
    /* Scalars after flattening the aggregates: more than six parameters or
     * more than two result scalars leave the function inline only. */
    int scalars=f->owner?1:0;
    for(int i=0;i<f->params.n;i++){
        Type t=((Var*)f->params.v[i])->ty;
        if(ssa_agg(t)){SsaLayout L;ssa_layout(t,&L);scalars+=L.n;if(!slice_type(t))g->aggregate=true;}else scalars++;
    }
    if(value_result){SsaLayout L;ssa_layout(f->result,&L);g->result_parts=L.n;if(!slice_type(f->result))g->aggregate=true;}
    else g->result_parts=g->result_type!=ST_VOID;
    g->inline_only=aggregate&&(scalars>6||g->result_parts>8);g->flat=aggregate&&!g->inline_only;
    if(g->inline_only)g->aggregate=true;
    /* An inline-only function is only expanded from its pass 1 body. */
    if(g->inline_only&&inlining){S=outer;ssa_bail_line=0;return NULL;}
    SsaFrame F={0};ssa_frame_init(&F,f);
    if(value_result)F.result_agg=ssa_result_vars(f->result);
    g->entry=ssa_block();ssa_start(g->entry);SB(g->entry)->sealed=true;
    int at=0;   /* argument register of the next scalar */
    if(f->owner){
        F.self_var=ssa_new_var(ST_REF);int v=ssa_new(SV_PARAM,ST_REF,g->entry);SV(v)->imm=0;SV(v)->nonnull=true;g->params[0]=v;ssa_write(F.self_var,g->entry,v);at=1;
    }
    for(int i=0;i<f->params.n;i++){
        Var *p=f->params.v[i];
        if(aggregate&&ssa_agg(p->ty)){
            SsaLayout L;int base=ssa_agg_var(&F,p,&L);
            for(int k=0;k<L.n;k++){int v=ssa_new(SV_PARAM,S->var_types.v[base+k],g->entry);SV(v)->imm=(uint64_t)at;SV(v)->ty=L.ty[k];if(at<6)g->params[at]=v;at++;ssa_write(base+k,g->entry,v);}
            continue;
        }
        if(inline_type(p->ty))ssa_bail();
        int v=ssa_new(SV_PARAM,ssa_type_of(p->ty),g->entry);SV(v)->imm=(uint64_t)at;SV(v)->ty=p->ty;if(at<6)g->params[at]=v;at++;ssa_local_set(&F,p,g->entry,v);
    }
    g->nparams=at;
    if(g->result_type!=ST_VOID)F.result_var=ssa_new_var(g->result_type);
    ssa_translate(&F,F.bf,g->entry);
    ssa_seal_all();ssa_simplify();ssa_optimize();ssa_simplify();ssa_finish();
    S=outer;return g;
}
/* ---- liveness and linear scan ---- */
/* Register pools of the target (x86_64 here; ssa_arm64.h swaps in its own
 * before allocation). Register numbers stay below 32. xcallee: f64 registers
 * preserved across calls (none on x86_64: f64 values crossing a call get a
 * frame slot). */
static const int ssa_x86_arg_regs[6]={7,6,8,9,10,11};           /* RDI RSI R8 R9 R10 R11 */
static const int ssa_x86_callee_regs[4]={3,12,13,14};            /* RBX R12 R13 R14 */
static const int ssa_x86_any_regs[10]={6,7,8,9,10,11,3,12,13,14};
static const int ssa_x86_xmm_regs[14]={2,3,4,5,6,7,8,9,10,11,12,13,14,15};
static const int *ssa_arg_regs=ssa_x86_arg_regs,*ssa_callee_regs=ssa_x86_callee_regs,*ssa_any_regs=ssa_x86_any_regs,*ssa_xmm_regs=ssa_x86_xmm_regs,*ssa_xcallee_regs=NULL;
static int ssa_ncallee=4,ssa_nany=10,ssa_nxmm=14,ssa_nxcallee=0;
static bool ssa_needs_location(SsaValue *v){return v->kind!=SV_CONST&&v->kind!=SV_STR&&!v->fused&&v->type!=ST_VOID&&v->uses>0&&!v->dead;}
static IntVec *ssa_segs;static int *ssa_seg_block,ssa_seg_current=-1;
static void ssa_use(int value,int pos){
    SsaValue *v=SV(value);if(pos>v->end)v->end=pos;if(pos<v->start)v->start=pos;
    if(ssa_seg_current<0)return;
    IntVec *g=&ssa_segs[value];
    if(ssa_seg_block[value]==ssa_seg_current){if(pos<g->v[g->n-2])g->v[g->n-2]=pos;if(pos>g->v[g->n-1])g->v[g->n-1]=pos;}
    else{ipush(g,pos);ipush(g,pos);ssa_seg_block[value]=ssa_seg_current;}
}
/* Live segments overlap (touching ends do not: an operand's last use and
 * the result of the same instruction may share a register). */
static bool ssa_conflict(int a,int b){
    IntVec *x=&ssa_segs[a],*y=&ssa_segs[b];int i=0,j=0;
    while(i<x->n&&j<y->n){
        int s1=x->v[i],e1=x->v[i+1],s2=y->v[j],e2=y->v[j+1];
        if(s1<e2&&s2<e1)return true;
        if(s1==e1&&s2<s1&&s1<e2)return true;
        if(s2==e2&&s1<s2&&s2<e1)return true;
        if(e1<e2)i+=2;else j+=2;
    }
    return false;
}
static bool ssa_fusable(SsaValue *c){return c->kind==SV_BIN&&ssa_compare(c->op)&&!ssa_f32(c->aty)&&!(floating(c->aty)&&(c->op==T_EQ||c->op==T_NE));}
static bool ssa_reg_free(IntVec *occ,int id){for(int q=0;q<occ->n;q++)if(ssa_conflict(occ->v[q],id))return false;return true;}
static bool ssa_in_pool(const int *pool,int size,int r){for(int p=0;p<size;p++)if(pool[p]==r)return true;return false;}
static void ssa_allocate(void){
    int nv=S->values.n,words=(nv+63)/64;IntVec ops={0};
    /* Fused compares: the only use is the branch of their own block, last. */
    for(int j=0;j<S->order.n;j++){
        SsaBlock *b=SB(S->order.v[j]);if(b->term!=SJ_BRANCH||!b->insts.n)continue;
        int last=b->insts.v[b->insts.n-1];SsaValue *c=SV(last);
        if(last==b->cond&&ssa_fusable(c)&&c->uses==1)c->fused=true;
    }
    int pos=0;
    for(int j=0;j<S->order.n;j++){
        SsaBlock *b=SB(S->order.v[j]);b->start=pos++;
        for(int k=0;k<b->phis.n;k++)SV(b->phis.v[k])->pos=b->start;
        for(int k=0;k<b->insts.n;k++)SV(b->insts.v[k])->pos=pos++;
        b->end=pos++;
        b->live_in=mem((size_t)words*8);b->live_out=mem((size_t)words*8);
    }
    #define SSA_SET(bits,i) ((bits)[(i)/64]|=UINT64_C(1)<<((i)%64))
    #define SSA_HAS(bits,i) (((bits)[(i)/64]>>((i)%64))&1)
    /* Upward-exposed uses per block, then the classic backward fixed point. */
    uint64_t **gen=mem((size_t)S->blocks.n*sizeof(*gen)),**kill=mem((size_t)S->blocks.n*sizeof(*kill));
    for(int j=0;j<S->order.n;j++){
        int id=S->order.v[j];SsaBlock *b=SB(id);gen[id]=mem((size_t)words*8);kill[id]=mem((size_t)words*8);
        for(int k=0;k<b->phis.n;k++)SSA_SET(kill[id],b->phis.v[k]);
        for(int k=0;k<b->insts.n;k++){
            ssa_operands(SV(b->insts.v[k]),&ops);
            for(int o=0;o<ops.n;o++)if(ssa_needs_location(SV(ops.v[o]))&&!SSA_HAS(kill[id],ops.v[o]))SSA_SET(gen[id],ops.v[o]);
            SSA_SET(kill[id],b->insts.v[k]);
        }
        int tail[9]={b->cond,b->ret};for(int q=0;q<7;q++)tail[2+q]=b->xret[q];
        for(int t=0;t<9;t++){
            int x=tail[t];if(x<0)continue;
            if(SV(x)->fused){ssa_operands(SV(x),&ops);for(int o=0;o<ops.n;o++)if(ssa_needs_location(SV(ops.v[o]))&&!SSA_HAS(kill[id],ops.v[o]))SSA_SET(gen[id],ops.v[o]);}
            else if(ssa_needs_location(SV(x))&&!SSA_HAS(kill[id],x))SSA_SET(gen[id],x);
        }
    }
    bool changed=true;
    while(changed){
        changed=false;
        for(int j=S->order.n-1;j>=0;j--){
            int id=S->order.v[j];SsaBlock *b=SB(id);
            for(int s=0;s<b->nsucc;s++){
                SsaBlock *t=SB(b->succ[s]);int index=-1;for(int p=0;p<t->preds.n;p++)if(t->preds.v[p]==id)index=p;
                for(int w=0;w<words;w++){uint64_t x=b->live_out[w]|t->live_in[w];if(x!=b->live_out[w]){b->live_out[w]=x;changed=true;}}
                for(int k=0;k<t->phis.n&&index>=0;k++){int a=SV(t->phis.v[k])->args[index];if(ssa_needs_location(SV(a))&&!SSA_HAS(b->live_out,a)){SSA_SET(b->live_out,a);changed=true;}}
            }
            for(int w=0;w<words;w++){uint64_t x=gen[id][w]|(b->live_out[w]&~kill[id][w]);if(x!=b->live_in[w]){b->live_in[w]=x;changed=true;}}
        }
    }
    /* One interval per value over the emission order (start/end), plus its
     * live segments: at most one per block, so a register can be shared
     * across the holes (a loop's exit path, for example). */
    for(int i=0;i<nv;i++){SsaValue *v=SV(i);v->start=INT_MAX;v->end=-1;}
    ssa_segs=mem((size_t)nv*sizeof(IntVec));ssa_seg_block=mem((size_t)nv*sizeof(int));for(int i=0;i<nv;i++)ssa_seg_block[i]=-1;
    for(int j=0;j<S->order.n;j++){
        int id=S->order.v[j];SsaBlock *b=SB(id);ssa_seg_current=id;
        for(int i=0;i<nv;i++)if(SSA_HAS(b->live_in,i))ssa_use(i,b->start);
        for(int k=0;k<b->phis.n;k++)ssa_use(b->phis.v[k],b->start);
        for(int k=0;k<b->insts.n;k++){
            SsaValue *v=SV(b->insts.v[k]);ssa_use(b->insts.v[k],v->pos);
            ssa_operands(v,&ops);for(int o=0;o<ops.n;o++)ssa_use(ops.v[o],v->fused?b->end:v->pos);
        }
        if(b->cond>=0)ssa_use(b->cond,b->end);if(b->ret>=0)ssa_use(b->ret,b->end);for(int q=0;q<7;q++)if(b->xret[q]>=0)ssa_use(b->xret[q],b->end);
        for(int s=0;s<b->nsucc;s++){
            SsaBlock *t=SB(b->succ[s]);for(int p=0;p<t->preds.n;p++)if(t->preds.v[p]==id)for(int k=0;k<t->phis.n;k++)ssa_use(SV(t->phis.v[k])->args[p],b->end);
        }
        for(int i=0;i<nv;i++)if(SSA_HAS(b->live_out,i))ssa_use(i,b->end);
    }
    ssa_seg_current=-1;
    /* The phi each value flows into, as an allocation hint. */
    int *feeds=mem((size_t)nv*sizeof(int));for(int i=0;i<nv;i++)feeds[i]=-1;
    for(int j=0;j<S->order.n;j++){SsaBlock *b=SB(S->order.v[j]);for(int k=0;k<b->phis.n;k++){SsaValue *phi=SV(b->phis.v[k]);for(int a=0;a<phi->nargs;a++)if(feeds[phi->args[a]]<0)feeds[phi->args[a]]=b->phis.v[k];}}
    IntVec calls={0};
    for(int j=0;j<S->order.n;j++){SsaBlock *b=SB(S->order.v[j]);for(int k=0;k<b->insts.n;k++){SsaValue *v=SV(b->insts.v[k]);if(ssa_calls(v))ipush(&calls,v->pos);}}
    IntVec list={0};
    for(int i=0;i<nv;i++){
        SsaValue *v=SV(i);if(!ssa_needs_location(v)||v->block<0||!SB(v->block)->reachable)continue;
        for(int c=0;c<calls.n;c++)if(v->start<calls.v[c]&&calls.v[c]<v->end){v->crosses=true;break;}
        ipush(&list,i);
    }
    /* Sort by start (insertion sort keeps it simple; lists are small). */
    for(int i=1;i<list.n;i++){int x=list.v[i],j=i-1;while(j>=0&&SV(list.v[j])->start>SV(x)->start){list.v[j+1]=list.v[j];j--;}list.v[j+1]=x;}
    IntVec active={0};IntVec gocc[32]={{0}},xocc[32]={{0}};
    /* Test knob: ASSIS_SSA_REGS=n shrinks the pools to exercise spilling. */
    const char *limit_text=getenv("ASSIS_SSA_REGS");int limit=limit_text?atoi(limit_text):32;if(limit<0)limit=0;
    for(int i=0;i<list.n;i++){
        int id=list.v[i];SsaValue *cur=SV(id);bool xmm=cur->type==ST_F64;IntVec *occ=xmm?xocc:gocc;
        int n=0;
        for(int k=0;k<active.n;k++){
            SsaValue *a=SV(active.v[k]);
            if(a->end<=cur->start){IntVec *o=&(a->type==ST_F64?xocc:gocc)[a->reg];int m=0;for(int q=0;q<o->n;q++)if(o->v[q]!=active.v[k])o->v[m++]=o->v[q];o->n=m;}
            else active.v[n++]=active.v[k];
        }
        active.n=n;
        if(xmm&&cur->crosses&&!ssa_nxcallee){cur->slot=S->slots++;continue;}
        const int *pool=xmm?(cur->crosses?ssa_xcallee_regs:ssa_xmm_regs):cur->crosses?ssa_callee_regs:ssa_any_regs;
        int size=xmm?(cur->crosses?ssa_nxcallee:ssa_nxmm):cur->crosses?ssa_ncallee:ssa_nany,reg=-1;if(size>limit)size=limit;
        /* Hints: the register of the phi this value feeds, of an operand of
         * this phi, or of this value's first operand (two-address forms). */
        int hints[8],nh=0;
        if(feeds[id]>=0&&SV(feeds[id])->reg>=0&&(SV(feeds[id])->type==ST_F64)==xmm)hints[nh++]=SV(feeds[id])->reg;
        if(cur->kind==SV_PHI)for(int k=0;k<cur->nargs&&nh<6;k++){SsaValue *o=SV(cur->args[k]);if(o->kind!=SV_CONST&&o->reg>=0&&(o->type==ST_F64)==xmm)hints[nh++]=o->reg;}
        if(cur->kind==SV_BIN&&cur->a>=0&&SV(cur->a)->reg>=0&&(SV(cur->a)->type==ST_F64)==xmm&&nh<8)hints[nh++]=SV(cur->a)->reg;
        for(int h=0;h<nh&&reg<0;h++)if(ssa_in_pool(pool,size,hints[h])&&ssa_reg_free(&occ[hints[h]],id))reg=hints[h];
        for(int p=0;p<size&&reg<0;p++)if(ssa_reg_free(&occ[pool[p]],id))reg=pool[p];
        if(reg<0){
            /* Spill the conflicting value that lives longest, if it is the
             * only one in its register and outlives this one. */
            int victim=-1,vreg=-1;
            for(int p=0;p<size;p++){
                int r=pool[p],only=-1,count=0;
                for(int q=0;q<occ[r].n;q++)if(ssa_conflict(occ[r].v[q],id)){only=occ[r].v[q];count++;}
                if(count==1&&(victim<0||SV(only)->end>SV(victim)->end)){victim=only;vreg=r;}
            }
            if(victim>=0&&SV(victim)->end>cur->end){
                reg=vreg;SV(victim)->reg=-1;SV(victim)->slot=S->slots++;
                IntVec *o=&occ[vreg];int m=0;for(int q=0;q<o->n;q++)if(o->v[q]!=victim)o->v[m++]=o->v[q];o->n=m;
                m=0;for(int k=0;k<active.n;k++)if(active.v[k]!=victim)active.v[m++]=active.v[k];active.n=m;
            }else{cur->slot=S->slots++;continue;}
        }
        cur->reg=reg;ipush(&occ[reg],id);ipush(&active,id);
    }
    for(int r=0;r<32;r++){free(gocc[r].v);free(xocc[r].v);}
    for(int i=0;i<nv;i++)free(ssa_segs[i].v);free(ssa_segs);free(ssa_seg_block);ssa_segs=NULL;free(feeds);
    for(int i=0;i<nv;i++){
        SsaValue *v=SV(i);if(v->reg<0)continue;
        if(v->type==ST_F64){if((target_windows&&v->reg>=6)||(target_arm64&&v->reg>=8&&v->reg<16))S->xsaved|=1u<<v->reg;}
        else for(int r=0;r<ssa_ncallee;r++)if(v->reg==ssa_callee_regs[r])S->saved|=1u<<r;
    }
    for(int j=0;j<S->order.n;j++){int id=S->order.v[j];free(gen[id]);free(kill[id]);}
    free(gen);free(kill);free(ops.v);free(calls.v);free(list.v);free(active.v);
    #undef SSA_SET
    #undef SSA_HAS
}
/* ---- x86_64 encoding helpers (any register, including R8-R15) ---- */
static int32_t ssa_disp(int slot){return -8*(slot+1);}
static void x_rr(unsigned opcode,int rm,int reg){u8(&code,0x48|(reg>=8?4:0)|(rm>=8?1:0));u8(&code,opcode);u8(&code,0xc0|((unsigned)(reg&7)<<3)|(unsigned)(rm&7));}
static void x_rm(unsigned opcode,int reg,int slot){u8(&code,0x48|(reg>=8?4:0));u8(&code,opcode);u8(&code,0x85|((unsigned)(reg&7)<<3));u32(&code,(uint32_t)ssa_disp(slot));}
static void x_mov(int dst,int src){if(dst!=src)x_rr(0x89,dst,src);}
static bool x_fits32(uint64_t v){return (int64_t)v>=INT32_MIN&&(int64_t)v<=INT32_MAX;}
static void x_imm(int reg,uint64_t value){
    if(value<=UINT32_MAX){if(reg>=8)u8(&code,0x41);u8(&code,0xb8+(unsigned)(reg&7));u32(&code,(uint32_t)value);}
    else if(x_fits32(value)){u8(&code,0x48|(reg>=8?1:0));u8(&code,0xc7);u8(&code,0xc0|(unsigned)(reg&7));u32(&code,(uint32_t)value);}
    else{u8(&code,0x48|(reg>=8?1:0));u8(&code,0xb8+(unsigned)(reg&7));u64(&code,value);}
}
static void x_op_imm(unsigned ext,int reg,uint64_t value){
    u8(&code,0x48|(reg>=8?1:0));
    if((int64_t)value>=-128&&(int64_t)value<=127){u8(&code,0x83);u8(&code,0xc0|(ext<<3)|(unsigned)(reg&7));u8(&code,(unsigned)(value&0xff));}
    else{u8(&code,0x81);u8(&code,0xc0|(ext<<3)|(unsigned)(reg&7));u32(&code,(uint32_t)value);}
}
static void x_unary(unsigned ext,int reg){u8(&code,0x48|(reg>=8?1:0));u8(&code,0xf7);u8(&code,0xc0|(ext<<3)|(unsigned)(reg&7));}
static void x_shift_imm(unsigned ext,int reg,unsigned count){u8(&code,0x48|(reg>=8?1:0));u8(&code,0xc1);u8(&code,0xc0|(ext<<3)|(unsigned)(reg&7));u8(&code,count);}
static void x_shift_cl(unsigned ext,int reg){u8(&code,0x48|(reg>=8?1:0));u8(&code,0xd3);u8(&code,0xc0|(ext<<3)|(unsigned)(reg&7));}
static void x_setcc(unsigned cc,int reg){
    u8(&code,0x40|(reg>=8?1:0));u8(&code,0x0f);u8(&code,0x90|cc);u8(&code,0xc0|(unsigned)(reg&7));
    u8(&code,0x48|(reg>=8?5:0));u8(&code,0x0f);u8(&code,0xb6);u8(&code,0xc0|((unsigned)(reg&7)<<3)|(unsigned)(reg&7));
}
static void x_push(int reg){if(reg>=8)u8(&code,0x41);u8(&code,0x50+(unsigned)(reg&7));}
static void x_pop(int reg){if(reg>=8)u8(&code,0x41);u8(&code,0x58+(unsigned)(reg&7));}
/* Generic [base + index*scale + disp] operand. op2 < 0: one opcode byte. */
static void x_memop(unsigned prefix,unsigned w,bool byte_reg,unsigned op1,int op2,int reg,int base,int index,int scale,int32_t disp){
    if(prefix)u8(&code,prefix);
    unsigned rex=w|(reg>=8?4u:0u)|(index>=8?2u:0u)|(base>=8?1u:0u);
    if(rex||(byte_reg&&reg>=4))u8(&code,0x40|rex);
    u8(&code,op1);if(op2>=0)u8(&code,(unsigned)op2);
    unsigned mod=(disp==0&&(base&7)!=5)?0:(disp>=-128&&disp<=127)?1:2;bool sib=index>=0||(base&7)==4;
    u8(&code,(mod<<6)|((unsigned)(reg&7)<<3)|(sib?4u:(unsigned)(base&7)));
    if(sib){unsigned ss=scale==8?3:scale==4?2:scale==2?1:0;u8(&code,(ss<<6)|((unsigned)((index>=0?index:4)&7)<<3)|(unsigned)(base&7));}
    if(mod==1)u8(&code,(unsigned)(disp&0xff));else if(mod==2)u32(&code,(uint32_t)disp);
}
static void x_sse(unsigned prefix,unsigned op,int dst,int src){
    u8(&code,prefix);if(dst>=8||src>=8)u8(&code,0x40|(dst>=8?4:0)|(src>=8?1:0));
    u8(&code,0x0f);u8(&code,op);u8(&code,0xc0|((unsigned)(dst&7)<<3)|(unsigned)(src&7));
}
static void x_movq_x_g(int x,int g){u8(&code,0x66);u8(&code,0x48|(x>=8?4:0)|(g>=8?1:0));u8(&code,0x0f);u8(&code,0x6e);u8(&code,0xc0|((unsigned)(x&7)<<3)|(unsigned)(g&7));}
static void x_movq_g_x(int g,int x){u8(&code,0x66);u8(&code,0x48|(x>=8?4:0)|(g>=8?1:0));u8(&code,0x0f);u8(&code,0x7e);u8(&code,0xc0|((unsigned)(x&7)<<3)|(unsigned)(g&7));}
static void x_cvtsi2sd(int x,int g){u8(&code,0xf2);u8(&code,0x48|(x>=8?4:0)|(g>=8?1:0));u8(&code,0x0f);u8(&code,0x2a);u8(&code,0xc0|((unsigned)(x&7)<<3)|(unsigned)(g&7));}
static void x_xslot(unsigned op,int x,int slot){x_memop(0xf2,0,false,0x0f,(int)op,x,RBP,-1,1,ssa_disp(slot));}
/* Sign or zero extension after an operation on a narrow integer. */
static void x_normalize(Type t,int r){
    if(!ssa_narrow(t))return;
    unsigned rr=(r>=8?5u:0u),modrm=0xc0|((unsigned)(r&7)<<3)|(unsigned)(r&7);
    switch(t.kind){
    case TY_I8:u8(&code,0x48|rr);INS(0x0f,0xbe);break;
    case TY_I16:u8(&code,0x48|rr);INS(0x0f,0xbf);break;
    case TY_I32:u8(&code,0x48|rr);INS(0x63);break;
    case TY_U8:u8(&code,0x40|rr);INS(0x0f,0xb6);break;
    case TY_U16:if(rr)u8(&code,0x40|rr);INS(0x0f,0xb7);break;
    case TY_U32:if(rr)u8(&code,0x40|rr);INS(0x89);break;
    default:return;
    }
    u8(&code,modrm);
}
/* GPR value, or the bits of an f64 value. */
static void ssa_get(int reg,int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_CONST)x_imm(reg,v->imm);
    else if(v->reg>=0&&v->type==ST_F64)x_movq_g_x(reg,v->reg);
    else if(v->reg>=0)x_mov(reg,v->reg);
    else if(v->slot>=0)x_rm(0x8b,reg,v->slot);
    else fatal("SSA: valor sem posição");
}
static void ssa_put(int value,int reg){
    SsaValue *v=SV(value);if(!ssa_needs_location(v))return;
    if(v->reg>=0&&v->type==ST_F64)x_movq_x_g(v->reg,reg);
    else if(v->reg>=0)x_mov(v->reg,reg);else x_rm(0x89,reg,v->slot);
}
static void ssa_xget(int x,int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_CONST){if(!v->imm)x_sse(0x66,0x57,x,x);else{x_imm(RAX,v->imm);x_movq_x_g(x,RAX);}}
    else if(v->reg>=0){if(v->reg!=x)x_sse(0x66,0x28,x,v->reg);}
    else if(v->slot>=0)x_xslot(0x10,x,v->slot);
    else fatal("SSA: valor sem posição");
}
static void ssa_xput(int value,int x){
    SsaValue *v=SV(value);if(!ssa_needs_location(v))return;
    if(v->reg>=0){if(v->reg!=x)x_sse(0x66,0x28,v->reg,x);}else x_xslot(0x11,x,v->slot);
}
static int ssa_reg_of(int value,int scratch){SsaValue *v=SV(value);if(v->kind!=SV_CONST&&v->reg>=0&&v->type!=ST_F64)return v->reg;ssa_get(scratch,value);return scratch;}
static void ssa_push(int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_STR){load_label(string_label(v->text,v->length));INS(0x50);return;}
    if(v->kind==SV_CONST&&x_fits32(v->imm)){u8(&code,0x68);u32(&code,(uint32_t)v->imm);return;}
    if(v->kind!=SV_CONST&&v->reg<0){u8(&code,0xff);u8(&code,0xb5);u32(&code,(uint32_t)ssa_disp(v->slot));return;}
    if(v->kind!=SV_CONST&&v->type!=ST_F64){x_push(v->reg);return;}
    ssa_get(RAX,value);INS(0x50);
}
/* Apply `dst op= b` for + - & | ^ * and cmp. */
static void ssa_apply(int op,int dst,int b){
    SsaValue *v=SV(b);static const unsigned ext_of[]={0,5,4,1,6,7};
    int k=op=='+'?0:op=='-'?1:op=='&'?2:op=='|'?3:op=='^'?4:op=='*'?-1:5;
    if(k<0){
        if(v->kind==SV_CONST&&x_fits32(v->imm)){u8(&code,0x48|(dst>=8?5:0));u8(&code,0x69);u8(&code,0xc0|((unsigned)(dst&7)<<3)|(unsigned)(dst&7));u32(&code,(uint32_t)v->imm);return;}
        int src=v->kind==SV_CONST||v->reg<0?(ssa_get(RCX,b),RCX):v->reg;
        u8(&code,0x48|(dst>=8?4:0)|(src>=8?1:0));u8(&code,0x0f);u8(&code,0xaf);u8(&code,0xc0|((unsigned)(dst&7)<<3)|(unsigned)(src&7));return;
    }
    static const unsigned rr[]={0x01,0x29,0x21,0x09,0x31,0x39};
    if(v->kind==SV_CONST&&x_fits32(v->imm)){x_op_imm(ext_of[k],dst,v->imm);return;}
    if(v->kind==SV_CONST){ssa_get(RCX,b);x_rr(rr[k],dst,RCX);return;}
    if(v->reg>=0)x_rr(rr[k],dst,v->reg);else x_rm(rr[k]+2,dst,v->slot);
}
static unsigned ssa_cc(int op,bool uns){
    if(uns)return op==T_EQ?4:op==T_NE?5:op=='<'?2:op==T_LE?6:op=='>'?7:3;
    return op==T_EQ?4:op==T_NE?5:op=='<'?0xc:op==T_LE?0xe:op=='>'?0xf:0xd;
}
static unsigned ssa_swap_cc(unsigned cc){
    switch(cc){case 0xc:return 0xf;case 0xf:return 0xc;case 0xe:return 0xd;case 0xd:return 0xe;case 2:return 7;case 7:return 2;case 6:return 3;case 3:return 6;default:return cc;}
}
/* Emit the flags of a compare and return its condition code. f64: ucomisd
 * with the operands ordered so that `above` tests are false on NaN. */
static unsigned ssa_emit_compare(SsaValue *c){
    int a=c->a,b=c->b,op=c->op;
    if(SV(a)->type==ST_F64){
        if(op=='<'||op==T_LE){int t=a;a=b;b=t;op=op=='<'?'>':T_GE;}
        SsaValue *L=SV(a),*R=SV(b);int left;
        if(L->kind!=SV_CONST&&L->reg>=0)left=L->reg;else{ssa_xget(0,a);left=0;}
        if(R->kind!=SV_CONST&&R->reg>=0)x_sse(0x66,0x2e,left,R->reg);
        else if(R->kind!=SV_CONST)x_memop(0x66,0,false,0x0f,0x2e,left,RBP,-1,1,ssa_disp(R->slot));
        else{ssa_xget(1,b);x_sse(0x66,0x2e,left,1);}
        return op=='>'?7:op==T_GE?3:op==T_EQ?4:5;
    }
    unsigned cc=ssa_cc(op,ssa_unsigned(c->aty));
    if(SV(a)->kind==SV_CONST&&SV(b)->kind!=SV_CONST){int t=a;a=b;b=t;cc=ssa_swap_cc(cc);}
    int left=SV(a)->kind!=SV_CONST&&SV(a)->reg>=0?SV(a)->reg:(ssa_get(RAX,a),RAX);
    ssa_apply(T_EQ,left,b);return cc;
}
static int ssa_order_index(int block){for(int j=0;j<S->order.n;j++)if(S->order.v[j]==block)return j;return -1;}
/* Parallel move with RAX (or XMM0) as the cycle temporary and RCX for memory
 * copies. All moves of one call share a register class. */
typedef struct {int dst_reg,dst_slot,src;int src_reg;} SsaMove;
static bool ssa_moving_xmm;
static int ssa_move_src_reg(SsaMove *m){if(m->src_reg>=0)return m->src_reg;SsaValue *v=SV(m->src);return v->kind==SV_CONST?-1:v->reg;}
static int ssa_move_src_slot(SsaMove *m){if(m->src_reg>=0)return -1;SsaValue *v=SV(m->src);return v->kind==SV_CONST?-1:v->reg>=0?-1:v->slot;}
static void ssa_emit_move(SsaMove *m){
    int sr=ssa_move_src_reg(m),ss=ssa_move_src_slot(m);
    if(ssa_moving_xmm){
        if(m->dst_reg>=0){if(sr>=0){if(sr!=m->dst_reg)x_sse(0x66,0x28,m->dst_reg,sr);}else if(ss>=0)x_xslot(0x10,m->dst_reg,ss);else ssa_xget(m->dst_reg,m->src);return;}
        if(sr>=0){x_xslot(0x11,sr,m->dst_slot);return;}
    }
    if(m->dst_reg>=0){
        if(sr>=0)x_mov(m->dst_reg,sr);else if(ss>=0)x_rm(0x8b,m->dst_reg,ss);else x_imm(m->dst_reg,SV(m->src)->imm);
    }else{
        if(sr>=0)x_rm(0x89,sr,m->dst_slot);
        else if(ss>=0){if(ss!=m->dst_slot){x_rm(0x8b,RCX,ss);x_rm(0x89,RCX,m->dst_slot);}}
        else if(x_fits32(SV(m->src)->imm)){u8(&code,0x48);u8(&code,0xc7);u8(&code,0x85);u32(&code,(uint32_t)ssa_disp(m->dst_slot));u32(&code,(uint32_t)SV(m->src)->imm);}
        else{x_imm(RCX,SV(m->src)->imm);x_rm(0x89,RCX,m->dst_slot);}
    }
}
static bool ssa_move_reads(SsaMove *m,SsaMove *d){
    if(d->dst_reg>=0)return ssa_move_src_reg(m)==d->dst_reg;
    return ssa_move_src_slot(m)==d->dst_slot;
}
static void ssa_parallel(SsaMove *moves,int n,bool xmm){
    ssa_moving_xmm=xmm;int pending=0;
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
            ssa_emit_move(&moves[i]);done[i]=true;left--;progress=true;
        }
        if(progress||!left)continue;
        /* Every pending destination is still read: save one in the temporary. */
        for(int i=0;i<n;i++){
            if(done[i])continue;SsaMove *d=&moves[i];int temp=xmm?0:RAX;
            if(xmm){if(d->dst_reg>=0)x_sse(0x66,0x28,0,d->dst_reg);else x_xslot(0x10,0,d->dst_slot);}
            else if(d->dst_reg>=0)x_mov(RAX,d->dst_reg);else x_rm(0x8b,RAX,d->dst_slot);
            for(int j=0;j<n;j++)if(!done[j]&&ssa_move_reads(&moves[j],d)){moves[j].src_reg=temp;}
            break;
        }
    }
    free(done);ssa_moving_xmm=false;
}
static void ssa_phi_moves(int from,int to){
    SsaBlock *t=SB(to);if(!t->phis.n)return;int index=-1;for(int p=0;p<t->preds.n;p++)if(t->preds.v[p]==from)index=p;
    if(index<0)fatal("SSA: aresta sem predecessor");
    SsaMove *moves=mem((size_t)t->phis.n*sizeof(*moves));
    for(int pass=0;pass<2;pass++){
        int n=0;
        for(int k=0;k<t->phis.n;k++){
            SsaValue *phi=SV(t->phis.v[k]);if(!ssa_needs_location(phi)||(phi->type==ST_F64)!=(pass==1))continue;
            SsaMove *m=&moves[n++];m->dst_reg=phi->reg;m->dst_slot=phi->reg>=0?-1:phi->slot;m->src=phi->args[index];m->src_reg=-1;
        }
        ssa_parallel(moves,n,pass==1);
    }
    free(moves);
}
static int ssa_xsaved_count(void){int n=0;for(int r=6;r<16;r++)if(S->xsaved&(1u<<r))n++;return n;}
static unsigned ssa_frame_bytes(void){
    unsigned saved=0;for(int r=0;r<ssa_ncallee;r++)if(S->saved&(1u<<r))saved++;
    unsigned bytes=((unsigned)S->slots+saved+2u*(unsigned)ssa_xsaved_count())*8;return (bytes+15)&~15u;
}
static void ssa_saves(bool restore){
    int index=S->slots;
    for(int r=0;r<4;r++)if(S->saved&(1u<<r)){x_rm(restore?0x8b:0x89,ssa_callee_regs[r],index);index++;}
    for(int r=6;r<16;r++)if(S->xsaved&(1u<<r)){x_memop(0xf3,0,false,0x0f,restore?0x6f:0x7f,r,RBP,-1,1,ssa_disp(index+1));index+=2;}
}
static void ssa_epilogue(void){ssa_saves(true);INS(0xc9,0xc3);}
static void ssa_emit_condition_branch(SsaBlock *b,int next){
    SsaValue *c=SV(b->cond);unsigned cc;
    if(c->fused)cc=ssa_emit_compare(c);
    else if(c->kind!=SV_CONST&&c->reg>=0){x_rr(0x85,c->reg,c->reg);cc=5;}
    else{ssa_get(RAX,b->cond);INS(0x48,0x85,0xc0);cc=5;}
    int yes=b->succ[0],no=b->succ[1];
    if(yes==next)branch_if(0x80|(cc^1),SB(no)->label);
    else{branch_if(0x80|cc,SB(yes)->label);if(no!=next)branch(SB(no)->label);}
}
static bool ssa_rotatable(SsaBlock *t){
    if(t->term!=SJ_BRANCH||t->insts.n>1)return false;
    if(t->insts.n==1&&!SV(t->insts.v[0])->fused)return false;
    return true;
}
static void ssa_access(bool store,Type ty,int reg,int base,int index,int scale,int32_t disp){
    if(ssa_f64(ty)){x_memop(0xf2,0,false,0x0f,store?0x11:0x10,reg,base,index,scale,disp);return;}
    if(ssa_f32(ty)){x_memop(0,0,false,store?0x89:0x8b,-1,reg,base,index,scale,disp);return;}
    int size=value_size(ty);bool sign=!ty.depth;
    if(store){
        if(size==8)x_memop(0,8,false,0x89,-1,reg,base,index,scale,disp);
        else if(size==4)x_memop(0,0,false,0x89,-1,reg,base,index,scale,disp);
        else if(size==2)x_memop(0x66,0,false,0x89,-1,reg,base,index,scale,disp);
        else x_memop(0,0,true,0x88,-1,reg,base,index,scale,disp);
        return;
    }
    if(size==8)x_memop(0,8,false,0x8b,-1,reg,base,index,scale,disp);
    else if(size==4){if(sign&&ty.kind==TY_I32)x_memop(0,8,false,0x63,-1,reg,base,index,scale,disp);else x_memop(0,0,false,0x8b,-1,reg,base,index,scale,disp);}
    else if(size==2){if(sign&&ty.kind==TY_I16)x_memop(0,8,false,0x0f,0xbf,reg,base,index,scale,disp);else x_memop(0,0,false,0x0f,0xb7,reg,base,index,scale,disp);}
    else{if(sign&&ty.kind==TY_I8)x_memop(0,8,false,0x0f,0xbe,reg,base,index,scale,disp);else x_memop(0,0,false,0x0f,0xb6,reg,base,index,scale,disp);}
}
/* Base in its register or RCX, index in its register or RDX (a constant
 * index folds into the displacement). */
static void ssa_memory_operand(SsaValue *v,int *base,int *index,int32_t *disp){
    *disp=(int32_t)v->imm;*index=-1;
    if(v->b>=0){
        SsaValue *i=SV(v->b);
        if(i->kind==SV_CONST&&x_fits32(i->imm)&&x_fits32((uint64_t)((int64_t)i->imm*v->scale+*disp)))*disp=(int32_t)((int64_t)i->imm*v->scale+*disp);
        else *index=ssa_reg_of(v->b,RDX);
    }
    *base=ssa_reg_of(v->a,RCX);
}
static int ssa_last_call=-1;
static int ssa_round8(int size){return (size+7)&~7;}
/* A field moved as raw bits through a general register. */
static Type ssa_bits_type(Type t){return ssa_f64(t)?type_i64:t;}
/* A flat call through the stack ABI (old emitter's callee, vtable): each
 * aggregate goes in a temporary below the arguments, passed by address,
 * and an aggregate result comes back through a hidden pointer pushed first;
 * its scalars are left in RAX and RDX for the SV_PART values. */
/* Without callee (closure, function pointer) v->tys holds the logical
 * argument types, the target first; the result is never an aggregate. */
static Type ssa_flat_param(SsaValue *v,int i,int receiver){
    if(i<receiver)return type_i64;
    return v->callee?((Var*)v->callee->params.v[i-receiver])->ty:v->tys[i];
}
static void ssa_flat_stack_call(SsaValue *v,int id){
    Function *callee=v->callee;int receiver=callee?(callee->owner?1:0):1,nlog=callee?callee->params.n+receiver:(int)v->imm;
    int *temp=mem((size_t)(nlog?nlog:1)*sizeof(int)),total=0,result_at=-1;
    for(int i=0;i<nlog;i++){
        temp[i]=-1;if(i<receiver)continue;Type t=ssa_flat_param(v,i,receiver);
        if(ssa_agg(t)){temp[i]=total;total+=ssa_round8(value_size(t));}
    }
    bool agg_result=callee&&ssa_agg(callee->result);if(agg_result){result_at=total;total+=ssa_round8(value_size(callee->result));}
    if(total){INS(0x48,0x81,0xec);u32(&code,(uint32_t)total);}
    for(int i=0,at=0;i<nlog;i++){
        if(temp[i]<0){at++;continue;}
        Type t=ssa_flat_param(v,i,receiver);SsaLayout L;ssa_layout(t,&L);int size=ssa_round8(value_size(t));
        for(int o=0;o<size;o+=8){x_memop(0,8,false,0xc7,-1,0,RSP,-1,1,temp[i]+o);u32(&code,0);}
        for(int k=0;k<L.n;k++,at++){
            int x=v->args[at];
            if(SV(x)->type==ST_F64){ssa_xget(0,x);ssa_access(true,L.ty[k],0,RSP,-1,1,temp[i]+L.offset[k]);}
            else ssa_access(true,L.ty[k],ssa_reg_of(x,RAX),RSP,-1,1,temp[i]+L.offset[k]);
        }
    }
    int pushed=0;
    if(agg_result){x_memop(0,8,false,0x8d,-1,RAX,RSP,-1,1,result_at);INS(0x50);pushed++;}
    for(int i=0,at=0;i<nlog;i++){
        if(temp[i]<0){ssa_push(v->args[at++]);pushed++;continue;}
        SsaLayout L;ssa_layout(ssa_flat_param(v,i,receiver),&L);at+=L.n;
        x_memop(0,8,false,0x8d,-1,RAX,RSP,-1,1,temp[i]+8*pushed);INS(0x50);pushed++;
    }
    if(v->mode==SC_INDIRECT){load_stack(RAX,(nlog-1)*8);INS(0xff,0xd0);}
    else if(v->mode){load_stack(RAX,(nlog-1)*8);call_virtual(v->op);}else call_label(callee->label);
    clean_stack(pushed);
    if(agg_result){
        /* RAX = the hidden pointer: each scalar straight to its part. */
        SsaLayout R;ssa_layout(callee->result,&R);movreg(RCX,RAX);
        for(int k=0;k<R.n;k++){
            int part=id+1+k;if(!ssa_needs_location(SV(part)))continue;
            if(SV(part)->type==ST_F64){int w=SV(part)->reg>=0?SV(part)->reg:0;ssa_access(false,R.ty[k],w,RCX,-1,1,R.offset[k]);ssa_xput(part,w);}
            else{ssa_access(false,R.ty[k],RAX,RCX,-1,1,R.offset[k]);ssa_put(part,RAX);}
        }
    }
    if(total){INS(0x48,0x81,0xc4);u32(&code,(uint32_t)total);}
    free(temp);
}
/* Registers of the scalars of an aggregate result (register ABI). */
static const int ssa_ret_regs[8]={0,2,1,6,7,8,9,10};    /* RAX RDX RCX RSI RDI R8 R9 R10 */
/* After a register ABI call: the result scalars to their parts. With more
 * than two, every source is saved on the stack first (a part may live in a
 * register that still holds another scalar). */
static void ssa_take_results(int id,int n){
    if(n<=2){
        for(int k=n-1;k>=0;k--){
            int part=id+1+k;SsaValue *p=SV(part);if(!ssa_needs_location(p))continue;
            if(p->type==ST_F64){int w=p->reg>=0?p->reg:0;x_movq_x_g(w,ssa_ret_regs[k]);ssa_xput(part,w);}else ssa_put(part,ssa_ret_regs[k]);
        }
        return;
    }
    for(int k=0;k<n;k++)x_push(ssa_ret_regs[k]);
    for(int k=n-1;k>=0;k--){
        int part=id+1+k;SsaValue *p=SV(part);INS(0x58);if(!ssa_needs_location(p))continue;
        if(p->type==ST_F64){int w=p->reg>=0?p->reg:0;x_movq_x_g(w,RAX);ssa_xput(part,w);}else ssa_put(part,RAX);
    }
}
/* Return: scalar 0 in RAX, the others of an aggregate in ssa_ret_regs. */
static void ssa_emit_return(SsaBlock *b){
    int n=0;while(n<7&&b->xret[n]>=0)n++;
    if(n==0){if(b->ret>=0)ssa_get(RAX,b->ret);else{INS(0x31,0xc0);}return;}
    if(n==1){ssa_get(RAX,b->ret);ssa_get(RDX,b->xret[0]);return;}
    ssa_push(b->ret);for(int k=0;k<n;k++)ssa_push(b->xret[k]);
    for(int k=n;k>=0;k--)x_pop(ssa_ret_regs[k]);
}
static void ssa_emit_value(int id){
    SsaValue *v=SV(id);
    if(v->kind!=SV_PART)ssa_last_call=v->kind==SV_CALL?id:-1;
    switch(v->kind){
    case SV_ADDR:{
        if(!ssa_needs_location(v))return;
        load_label(v->callee?(v->op?v->callee->callback_label:v->callee->label):string_label(v->text,v->length));ssa_put(id,RAX);return;
    }
    case SV_PTRADD:{
        if(!ssa_needs_location(v))return;
        int w=v->reg>=0?v->reg:RAX,base=ssa_reg_of(v->a,RCX);uint64_t k;
        if(ssa_is_const(v->b,&k)&&x_fits32((uint64_t)((int64_t)k*v->scale)))x_memop(0,8,false,0x8d,-1,w,base,-1,1,(int32_t)((int64_t)k*v->scale));
        else x_memop(0,8,false,0x8d,-1,w,base,ssa_reg_of(v->b,RDX),v->scale,0);
        ssa_put(id,w);return;
    }
    case SV_BITS:{
        if(!ssa_needs_location(v))return;
        if(v->type==ST_F64){int w=v->reg>=0?v->reg:0;ssa_get(RAX,v->a);x_movq_x_g(w,RAX);ssa_xput(id,w);return;}
        int w=v->reg>=0?v->reg:RAX;ssa_get(w,v->a);ssa_put(id,w);return;
    }
    case SV_PART:if(ssa_last_call!=v->op)fatal("SSA: parte de resultado longe da chamada");return;   /* written by its call */
    case SV_PARAM:case SV_PHI:case SV_CONST:case SV_STR:return;
    case SV_NEG:case SV_NOT:case SV_LNOT:{
        if(!ssa_needs_location(v))return;
        if(ssa_f32(v->ty)){ssa_get(RAX,v->a);INS(0x35);u32(&code,0x80000000u);ssa_put(id,RAX);return;}
        if(v->type==ST_F64){int w=v->reg>=0?v->reg:0;ssa_xget(w,v->a);x_imm(RAX,UINT64_C(0x8000000000000000));x_movq_x_g(1,RAX);x_sse(0x66,0x57,w,1);ssa_xput(id,w);return;}
        int w=v->reg>=0?v->reg:RAX;ssa_get(w,v->a);
        if(v->kind==SV_LNOT)x_op_imm(6,w,1);else{x_unary(v->kind==SV_NEG?3:2,w);x_normalize(v->ty,w);}ssa_put(id,w);return;
    }
    case SV_BIN:{
        if(v->fused)return;
        if(ssa_f32(v->aty)){if(!ssa_needs_location(v))return;ssa_get(RAX,v->a);ssa_get(RCX,v->b);gen_float_operation(v->op,v->aty);ssa_put(id,RAX);return;}
        int op=v->op;uint64_t k=0;bool constant=ssa_is_const(v->b,&k);
        if(ssa_compare(op)){
            if(!ssa_needs_location(v))return;unsigned cc=ssa_emit_compare(v);int w=v->reg>=0?v->reg:RAX;
            if(floating(v->aty)&&(op==T_EQ||op==T_NE)){
                if(op==T_EQ){INS(0x0f,0x94,0xc0,0x0f,0x9b,0xc1,0x20,0xc8);}else{INS(0x0f,0x95,0xc0,0x0f,0x9a,0xc1,0x08,0xc8);}
                INS(0x48,0x0f,0xb6,0xc0);ssa_put(id,RAX);return;
            }
            x_setcc(cc,w);ssa_put(id,w);return;
        }
        if(v->type==ST_F64){
            if(!ssa_needs_location(v))return;
            int w=v->reg>=0?v->reg:0,bsrc=-1;unsigned opc=xmm_opcode(op);bool comm=op=='+'||op=='*';SsaValue *A=SV(v->a),*B=SV(v->b);
            bool a_in=A->kind!=SV_CONST&&A->reg==w,b_in=B->kind!=SV_CONST&&B->reg==w;
            if(b_in&&!a_in){
                if(comm){
                    if(A->kind!=SV_CONST&&A->reg>=0)x_sse(0xf2,opc,w,A->reg);
                    else if(A->kind!=SV_CONST)x_memop(0xf2,0,false,0x0f,(int)opc,w,RBP,-1,1,ssa_disp(A->slot));
                    else{ssa_xget(1,v->a);x_sse(0xf2,opc,w,1);}
                    ssa_xput(id,w);return;
                }
                x_sse(0x66,0x28,1,w);bsrc=1;
            }
            ssa_xget(w,v->a);
            if(bsrc>=0)x_sse(0xf2,opc,w,bsrc);
            else if(B->kind!=SV_CONST&&B->reg>=0)x_sse(0xf2,opc,w,B->reg);
            else if(B->kind!=SV_CONST)x_memop(0xf2,0,false,0x0f,(int)opc,w,RBP,-1,1,ssa_disp(B->slot));
            else{ssa_xget(1,v->b);x_sse(0xf2,opc,w,1);}
            ssa_xput(id,w);return;
        }
        if(op=='/'||op=='%'){
            bool uns=ssa_unsigned(v->ty);
            if(!uns&&constant&&k){ssa_get(RAX,v->a);immediate_operation(op,k);x_normalize(v->ty,RAX);ssa_put(id,RAX);return;}
            ssa_get(RCX,v->b);ssa_get(RAX,v->a);
            if(!(constant&&k)){INS(0x48,0x85,0xc9);trap_if(0x84,op=='/'?2:8,v->site);}
            if(uns){INS(0x31,0xd2,0x48,0xf7,0xf1);if(op=='%')movreg(RAX,RDX);}
            else{
                int safe=new_label(),done=new_label();
                INS(0x48,0x83,0xf9,0xff);branch_if(0x85,safe);
                if(op=='/'){INS(0x48,0xf7,0xd8);}else{INS(0x31,0xc0);}branch(done);
                mark(safe,&code);INS(0x48,0x99,0x48,0xf7,0xf9);if(op=='%')movreg(RAX,RDX);mark(done,&code);
            }
            x_normalize(v->ty,RAX);ssa_put(id,RAX);return;
        }
        if(op==T_SHL||op==T_SHR){
            unsigned ext=op==T_SHL?4:ssa_unsigned(v->ty)?5:7;uint64_t limit=(uint64_t)ssa_shift_limit(v->ty);
            if(constant&&k<=limit){if(!ssa_needs_location(v))return;int w=v->reg>=0?v->reg:RAX;ssa_get(w,v->a);x_shift_imm(ext,w,(unsigned)k);x_normalize(v->ty,w);ssa_put(id,w);return;}
            ssa_get(RCX,v->b);INS(0x48,0x83,0xf9);u8(&code,(unsigned)limit);trap_if(0x87,3,v->site);
            int w=v->reg>=0?v->reg:RAX;ssa_get(w,v->a);x_shift_cl(ext,w);x_normalize(v->ty,w);ssa_put(id,w);return;
        }
        if(!ssa_needs_location(v))return;
        bool commutative=op=='+'||op=='*'||op=='&'||op=='|'||op=='^';
        SsaValue *b=SV(v->b);bool b_in_dst=v->reg>=0&&b->kind!=SV_CONST&&b->reg==v->reg;
        if(b_in_dst&&commutative){ssa_apply(op,v->reg,v->a);x_normalize(v->ty,v->reg);return;}
        int w=v->reg>=0&&!b_in_dst?v->reg:RAX;
        /* Three-operand add: lea dst,[a+b] or [a+k], when a sits in another register. */
        bool wide=(v->ty.kind==TY_I64||v->ty.kind==TY_U64)&&!v->ty.depth;
        if(wide&&(op=='+'||(op=='-'&&constant))&&v->reg>=0&&SV(v->a)->kind!=SV_CONST&&SV(v->a)->reg>=0&&SV(v->a)->reg!=v->reg){
            int src=SV(v->a)->reg;
            if(constant){int64_t d=op=='-'?-(int64_t)k:(int64_t)k;if(d>=INT32_MIN&&d<=INT32_MAX&&d!=0){x_memop(0,8,false,0x8d,-1,v->reg,src,-1,1,(int32_t)d);return;}}
            else if(op=='+'&&b->reg>=0&&b->reg!=v->reg){x_memop(0,8,false,0x8d,-1,v->reg,src,b->reg,1,0);return;}
        }
        if(op=='*'&&constant&&x_fits32(k)&&SV(v->a)->kind!=SV_CONST&&SV(v->a)->reg>=0){
            int src=SV(v->a)->reg;
            u8(&code,0x48|(w>=8?4:0)|(src>=8?1:0));u8(&code,0x69);u8(&code,0xc0|((unsigned)(w&7)<<3)|(unsigned)(src&7));u32(&code,(uint32_t)k);
            x_normalize(v->ty,w);ssa_put(id,w);return;
        }
        ssa_get(w,v->a);ssa_apply(op,w,v->b);x_normalize(v->ty,w);ssa_put(id,w);return;
    }
    case SV_CAST:{
        if(!ssa_needs_location(v))return;
        int fc=SV(v->a)->type,tc=v->type;
        if(ssa_f32(v->ty)||ssa_f32(v->aty)){
            ssa_get(RAX,v->a);
            if(v->op==T_BOOL){if(ssa_f32(v->aty)){INS(0x25);u32(&code,0x7fffffffu);}else if(fc==ST_F64){immediate(RDX,UINT64_C(0x7fffffffffffffff));INS(0x48,0x21,0xd0);}INS(0x48,0x85,0xc0);bool_result(0x95);}
            else gen_numeric_cast(v->aty,v->ty);
            ssa_put(id,RAX);return;
        }
        if(v->op!=T_BOOL&&tc==ST_INT&&(fc==ST_INT||fc==ST_BOOL)){int w=v->reg>=0?v->reg:RAX;ssa_get(w,v->a);x_normalize(v->ty,w);ssa_put(id,w);return;}
        if(v->op!=T_BOOL&&tc==ST_F64&&fc==ST_INT&&v->aty.kind!=TY_U64){
            int g=ssa_reg_of(v->a,RAX),w=v->reg>=0?v->reg:0;x_sse(0x66,0x57,w,w);x_cvtsi2sd(w,g);ssa_xput(id,w);return;
        }
        ssa_get(RAX,v->a);
        if(v->op==T_BOOL){if(fc==ST_F64){immediate(RDX,UINT64_C(0x7fffffffffffffff));INS(0x48,0x21,0xd0);}INS(0x48,0x85,0xc0);bool_result(0x95);}
        else gen_numeric_cast(v->aty,v->ty);
        ssa_put(id,RAX);return;
    }
    case SV_LOAD:{
        if(!ssa_needs_location(v))return;
        int base,index;int32_t disp;ssa_memory_operand(v,&base,&index,&disp);
        int skip=-1;if(v->guard){x_rr(0x85,base,base);skip=new_label();branch_if(0x84,skip);}
        if(v->type==ST_F64){int w=v->reg>=0?v->reg:0;ssa_access(false,v->ty,w,base,index,v->scale,disp);ssa_xput(id,w);}
        else{int w=v->reg>=0?v->reg:RAX;ssa_access(false,v->ty,w,base,index,v->scale,disp);ssa_put(id,w);}
        if(skip>=0)mark(skip,&code);
        return;
    }
    case SV_STORE:{
        int base,index;int32_t disp;ssa_memory_operand(v,&base,&index,&disp);
        int value=v->args[0];SsaValue *x=SV(value);int r;
        if(ssa_f64(v->ty)){if(x->kind!=SV_CONST&&x->reg>=0)r=x->reg;else{ssa_xget(0,value);r=0;}}
        else r=ssa_reg_of(value,RAX);
        ssa_access(true,v->ty,r,base,index,v->scale,disp);return;
    }
    case SV_NULLCHK:{int r=ssa_reg_of(v->a,RAX);x_rr(0x85,r,r);trap_if(0x84,1,v->site);return;}
    case SV_BOUNDCHK:{int r=ssa_reg_of(v->a,RAX);ssa_apply(T_EQ,r,v->b);trap_if(0x83,v->op?v->op:9,v->site);return;}
    case SV_FRAME:{
        if(!ssa_needs_location(v))return;
        int w=v->reg>=0?v->reg:RAX;x_memop(0,8,false,0x8d,-1,w,RBP,-1,1,ssa_disp((int)v->imm));ssa_put(id,w);return;
    }
    case SV_ISA:{
        if(!ssa_needs_location(v))return;
        Vec *m=&v->bv->matches;int yes=new_label(),no=new_label(),done=new_label();
        ssa_get(RDX,v->a);INS(0x48,0x85,0xd2);branch_if(0x84,no);INS(0x48,0x8b,0x0a);
        for(int i=0;i<m->n;i++){load_label(((Class*)m->v[i])->label);INS(0x48,0x39,0xc8);branch_if(0x84,yes);}
        mark(no,&code);INS(0x31,0xc0);branch(done);
        mark(yes,&code);if(v->type==ST_BOOL){INS(0xb8);u32(&code,1);}else{INS(0x48,0x89,0xd0);}
        mark(done,&code);ssa_put(id,RAX);return;
    }
    case SV_STRLEN:{
        if(!ssa_needs_location(v))return;
        int done=new_label(),loop=new_label();ssa_get(RCX,v->a);INS(0x31,0xc0,0x48,0x85,0xc9);branch_if(0x84,done);
        mark(loop,&code);INS(0x80,0x3c,0x01,0x00);branch_if(0x84,done);INS(0x48,0xff,0xc0);branch(loop);
        mark(done,&code);ssa_put(id,RAX);return;
    }
    case SV_STREQ:{
        if(!ssa_needs_location(v))return;
        int yes=new_label(),no=new_label(),loop=new_label(),done=new_label();
        ssa_get(RCX,v->a);ssa_get(RDX,v->b);
        INS(0x48,0x39,0xd1);branch_if(0x84,yes);INS(0x48,0x85,0xc9);branch_if(0x84,no);INS(0x48,0x85,0xd2);branch_if(0x84,no);
        mark(loop,&code);INS(0x0f,0xb6,0x01,0x3a,0x02);branch_if(0x85,no);INS(0x84,0xc0);branch_if(0x84,yes);INS(0x48,0xff,0xc1,0x48,0xff,0xc2);branch(loop);
        mark(yes,&code);INS(0xb8);u32(&code,v->op==T_EQ?1u:0u);branch(done);
        mark(no,&code);INS(0xb8);u32(&code,v->op==T_EQ?0u:1u);
        mark(done,&code);ssa_put(id,RAX);return;
    }
    case SV_DROP:ssa_get(RAX,v->a);gen_release(v->ty);return;
    case SV_ALLOC:{
        BackendValue *c=v->bv;
        immediate(RDI,(uint64_t)c->layout->size);site(RSI,v->site);rt_call(v->op?RT_try_alloc:RT_alloc);
        int refused=-1;if(v->op){INS(0x48,0x85,0xc0);refused=new_label();branch_if(0x84,refused);}
        if(c->tagged){INS(0x48,0xc7,0x00);u32(&code,(uint32_t)c->offset);}
        else{
            movreg(RDX,RAX);load_label(c->layout->label);INS(0x48,0x89,0x02);
            for(int i=0;i<c->fields.n;i++){Field *f=c->fields.v[i];if(equal_type(f->ty,type_str)){load_label(string_label("",0));INS(0x48,0x89,0x82);u32(&code,(uint32_t)f->offset);}}
            movreg(RAX,RDX);
        }
        if(refused>=0)mark(refused,&code);
        ssa_put(id,RAX);return;
    }
    case SV_RTALLOC:{
        ssa_get(RAX,v->a);
        if(v->op==T_BUFFER||v->op==T_TRY_BUFFER){
            int valid=new_label(),sized=new_label();immediate(RCX,(uint64_t)INT64_MAX/(unsigned)value_size(v->ty));INS(0x48,0x39,0xc8);branch_if(0x86,valid);
            if(v->op==T_TRY_BUFFER){immediate(RAX,UINT64_MAX);branch(sized);}else panic_at(4,v->site);
            mark(valid,&code);if(value_size(v->ty)>1){INS(0x48,0x69,0xc0);u32(&code,(uint32_t)value_size(v->ty));}mark(sized,&code);
        }
        movreg(RDI,RAX);site(RSI,v->site);rt_call(v->op==T_TRY_BUFFER?RT_try_alloc:RT_alloc);ssa_put(id,RAX);return;
    }
    case SV_RT:{
        /* Arguments pushed in order, popped into RDI, RSI, RDX (and RCX: a
         * slice's count); then the old emitter's checks and call. */
        static const int regs[4]={RDI,RSI,RDX,RCX};int n=v->nargs;
        for(int i=0;i<n;i++)ssa_push(v->args[i]);
        for(int i=n-1;i>=0;i--)INS((uint8_t)(0x58+regs[i]));
        switch(v->op){
        case T_NOW:rt_call(RT_now);break;case T_CIVIL:rt_call(RT_civil);break;case T_ARGC:rt_call(RT_argc);break;case T_IO_ERROR:rt_call(RT_io_error);break;
        case T_SLEEP:rt_call(RT_sleep);break;case T_FILE_REMOVE:rt_call(RT_file_remove);break;case T_FILE_SYNC:rt_call(RT_file_sync);break;
        case T_ARG_LEN:rt_call(RT_arg_len);break;case T_FILE_CLOSE:rt_call(RT_file_close);break;
        case T_FILE_OPEN:rt_call(RT_file_open);break;case T_FILE_REPLACE:rt_call(RT_file_replace);break;
        case T_FILE_READ:case T_FILE_WRITE:case T_ARG_COPY:case T_WRITE_BYTES:
            if(v->mode==BM_SLICE){INS(0x48,0x39,0xca);trap_if(0x87,4,v->site);}
            else if(v->mode==BM_BUFFER){INS(0x48,0x3b,0x56,0xf0);trap_if(0x87,4,v->site);}
            rt_call(v->op==T_FILE_READ?RT_file_read:v->op==T_FILE_WRITE?RT_file_write:v->op==T_WRITE_BYTES?RT_stdout_write:RT_arg_copy);break;
        case T_GROW:{
            int size=value_size(v->aty);movreg(RAX,RSI);immediate(RCX,(uint64_t)INT64_MAX/(unsigned)size);INS(0x48,0x39,0xc8);trap_if(0x87,4,v->site);
            if(size>1){INS(0x48,0x69,0xc0);u32(&code,(uint32_t)size);}
            movreg(RSI,RAX);site(RDX,v->site);rt_call(RT_realloc);break;
        }
        case T_READ:
            if(v->mode==BM_BUFFER){INS(0x48,0x3b,0x77,0xf0);trap_if(0x87,4,v->site);}
            site(RDX,v->site);rt_call(RT_read);break;
        default:fatal("SSA: intrínseco inválido");
        }
        if(v->type!=ST_VOID)ssa_put(id,RAX);
        return;
    }
    case SV_CALL:{
        Function *callee=v->callee;int n=v->nargs;
        if(v->flat&&(v->mode||!callee->ssa)){ssa_flat_stack_call(v,id);if(v->type!=ST_VOID)ssa_put(id,RAX);return;}
        if(!v->mode&&callee->ssa){
            SsaMove *moves=mem((size_t)(n?n:1)*sizeof(*moves));int m=0;
            for(int i=0;i<n;i++)if(SV(v->args[i])->type!=ST_F64){moves[m].dst_reg=ssa_arg_regs[i];moves[m].dst_slot=-1;moves[m].src=v->args[i];moves[m].src_reg=-1;m++;}
            ssa_parallel(moves,m,false);free(moves);
            for(int i=0;i<n;i++)if(SV(v->args[i])->type==ST_F64)ssa_get(ssa_arg_regs[i],v->args[i]);
            u8(&code,0xe8);fix(&code,callee->ssa_label,true);
        }else{
            for(int i=0;i<n;i++)ssa_push(v->args[i]);
            if(v->mode==SC_INDIRECT){load_stack(RAX,(n-1)*8);INS(0xff,0xd0);}
            else if(v->mode){load_stack(RAX,(n-1)*8);call_virtual(v->op);}else call_label(callee->label);
            clean_stack(n);
        }
        if(v->type!=ST_VOID)ssa_put(id,RAX);
        if(v->scale)ssa_take_results(id,v->scale);
        return;
    }
    case SV_PRINT:{
        int n=v->nargs,count=(int)v->imm,fd=v->mode?v->mode:1;for(int i=0;i<n;i++)ssa_push(v->args[i]);
        for(int i=0,at=0;i<count;i++){
            if(i&&v->op!=T_WRITE){immediate(RDI,32);immediate(RSI,(uint64_t)fd);rt_call(RT_print_char);}
            Type t=v->tys[i];
            if(slice_type(t)){load_stack(RSI,(n-1-at)*8);load_stack(RDX,(n-2-at)*8);immediate(RDI,(uint64_t)fd);rt_call(RT_write);at+=2;continue;}
            int type=SV(v->args[at])->type;load_stack(RDI,(n-1-at)*8);immediate(RSI,(uint64_t)fd);at++;
            if(ssa_f32(t)){movreg(RAX,RDI);gen_numeric_cast(t,(Type){TY_F64,0,NULL,NULL});movreg(RDI,RAX);rt_call(RT_print_float);continue;}
            rt_call(type==ST_STR?RT_print_str:type==ST_F64?RT_print_float:type==ST_BOOL?RT_print_bool:type==ST_REF?RT_print_ptr:ssa_unsigned(t)?RT_print_uint:RT_print_int);
        }
        clean_stack(n);if(v->op!=T_WRITE){immediate(RDI,10);immediate(RSI,(uint64_t)fd);rt_call(RT_print_char);}
        return;
    }
    default:fatal("SSA: opcode inválido");
    }
}
/* Stack ABI entry of a flat function: an aggregate argument is the address
 * of the caller's copy, an aggregate result goes through the hidden pointer
 * pushed before the arguments, which is also returned in RAX. */
static void ssa_flat_entry(Function *f){
    int receiver=f->owner?1:0,nlog=f->params.n+receiver,at=0;
    for(int i=0;i<nlog;i++){
        int32_t off=8+8*(nlog-1-i);Type t=i<receiver?type_i64:((Var*)f->params.v[i-receiver])->ty;
        if(i<receiver||!ssa_agg(t)){x_memop(0,8,false,0x8b,-1,ssa_arg_regs[at++],RSP,-1,1,off);continue;}
        SsaLayout L;ssa_layout(t,&L);x_memop(0,8,false,0x8b,-1,RAX,RSP,-1,1,off);
        for(int k=0;k<L.n;k++)ssa_access(false,ssa_bits_type(L.ty[k]),ssa_arg_regs[at++],RAX,-1,1,L.offset[k]);
    }
    if(!ssa_agg(f->result))return;
    SsaLayout R;ssa_layout(f->result,&R);int size=ssa_round8(value_size(f->result));
    u8(&code,0xe8);fix(&code,f->ssa_label,true);
    x_memop(0,8,false,0x8b,-1,11,RSP,-1,1,8+8*nlog);
    for(int o=0;o<size;o+=8){x_memop(0,8,false,0xc7,-1,0,11,-1,1,o);u32(&code,0);}
    for(int k=0;k<R.n;k++)ssa_access(true,ssa_bits_type(R.ty[k]),ssa_ret_regs[k],11,-1,1,R.offset[k]);
    x_mov(RAX,11);INS(0xc3);
}
static void ssa_emit(Function *f){
    S=f->ssa;cold_active=true;spill_count=0;
    unsigned bytes=ssa_frame_bytes();
    /* Stack ABI entry: arguments pushed left to right by the caller. */
    if(S->flat)ssa_flat_entry(f);
    else for(int i=0;i<S->nparams;i++){int reg=ssa_arg_regs[i];u8(&code,0x48|(reg>=8?4:0));u8(&code,0x8b);u8(&code,0x84|((unsigned)(reg&7)<<3));u8(&code,0x24);u32(&code,(uint32_t)(8+8*(S->nparams-1-i)));}
    mark(f->ssa_label,&code);
    INS(0x55,0x48,0x89,0xe5);
    movreg(RAX,RSP);INS(0x48,0x2d);u32(&code,bytes);INS(0x49,0x3b,0x47,0x68);trap_if(0x82,11,f->t);
    if(bytes){INS(0x48,0x81,0xec);u32(&code,bytes);}
    ssa_saves(false);
    /* f64 parameters first (their argument registers may be overwritten by
     * the integer moves), then the integer parallel move. */
    for(int i=0;i<S->nparams;i++){
        SsaValue *p=SV(S->params[i]);if(!ssa_needs_location(p)||p->type!=ST_F64)continue;
        if(p->reg>=0)x_movq_x_g(p->reg,ssa_arg_regs[i]);else x_rm(0x89,ssa_arg_regs[i],p->slot);
    }
    SsaMove moves[6];int n=0;
    for(int i=0;i<S->nparams;i++){
        SsaValue *p=SV(S->params[i]);if(!ssa_needs_location(p)||p->type==ST_F64)continue;
        moves[n].dst_reg=p->reg;moves[n].dst_slot=p->reg>=0?-1:p->slot;moves[n].src=S->params[i];moves[n].src_reg=ssa_arg_regs[i];n++;
    }
    ssa_parallel(moves,n,false);
    for(int j=0;j<S->order.n;j++)SB(S->order.v[j])->label=new_label();
    for(int j=0;j<S->order.n;j++){
        int id=S->order.v[j];SsaBlock *b=SB(id);int next=j+1<S->order.n?S->order.v[j+1]:-1;
        mark(b->label,&code);
        for(int k=0;k<b->insts.n;k++)ssa_emit_value(b->insts.v[k]);
        switch(b->term){
        case SJ_JUMP:{
            int target=b->succ[0];ssa_phi_moves(id,target);
            SsaBlock *t=SB(target);
            if(target!=next&&ssa_rotatable(t)&&ssa_order_index(target)<=j){
                /* Loop rotation: repeat the header test at the back edge. */
                ssa_emit_condition_branch(t,next);break;
            }
            if(target!=next)branch(t->label);break;
        }
        case SJ_BRANCH:ssa_emit_condition_branch(b,next);break;
        case SJ_RET:ssa_emit_return(b);ssa_epilogue();break;
        case SJ_TRAP:panic_at(b->reason,b->site?b->site:f->t);break;
        default:fatal("SSA: bloco sem terminador");
        }
    }
    for(int i=0;i<cold_traps.n;i++){ColdTrap *trap=cold_traps.v[i];if(!trap->site)trap->site=f->t;}
    emit_cold_traps();cold_active=false;S=NULL;
}
static const char *ssa_kind_name(int kind){
    static const char *names[]={"const","param","phi","bin","neg","not","lnot","call","print","str","cast","load","store","nullchk","boundchk","drop","alloc","rtalloc","addr","ptradd","part","bits"};
    return kind>=0&&kind<(int)(sizeof(names)/sizeof(*names))?names[kind]:"?";
}
static void ssa_dump(Function *f){
    SsaFunction *g=f->ssa;SsaFunction *outer=S;S=g;
    fprintf(stderr,"ssa %s: %d valores, %d blocos, %d slots\n",f->t->text,g->values.n,g->order.n,g->slots);
    for(int j=0;j<g->order.n;j++){
        SsaBlock *b=SB(g->order.v[j]);fprintf(stderr,"  b%d [%d..%d] preds",g->order.v[j],b->start,b->end);for(int p=0;p<b->preds.n;p++)fprintf(stderr," b%d",b->preds.v[p]);fputc('\n',stderr);
        IntVec *lists[2]={&b->phis,&b->insts};
        for(int l=0;l<2;l++)for(int k=0;k<lists[l]->n;k++){
            SsaValue *v=SV(lists[l]->v[k]);fprintf(stderr,"    v%d = %s t%d op%d a=%d b=%d imm=%lld reg=%d slot=%d [%d,%d]%s%s%s",lists[l]->v[k],ssa_kind_name(v->kind),v->type,v->op,v->a,v->b,(long long)v->imm,v->reg,v->slot,v->start,v->end,v->fused?" fused":"",v->crosses?" crosses":"",v->guard?" guard":"");if(v->kind==SV_LOAD||v->kind==SV_STORE)fprintf(stderr," mem%d",v->mem);
            for(int a=0;a<v->nargs;a++)fprintf(stderr," %d",v->args[a]);fputc('\n',stderr);
        }
        fprintf(stderr,"    term %d cond=%d ret=%d",b->term,b->cond,b->ret);for(int q=0;q<7;q++)if(b->xret[q]>=0)fprintf(stderr," ret%d=%d",q+1,b->xret[q]);fprintf(stderr," succ");for(int s=0;s<b->nsucc;s++)fprintf(stderr," b%d",b->succ[s]);fputc('\n',stderr);
    }
    S=outer;
}
static void ssa_arm64_select(void);
static bool ssa_arm64_supported(void);
static void prepare_ssa(void){
    if(!optimize||debug_symbols||target_page||ssa_disabled)return;
    if(target_arm64)ssa_arm64_select();
    /* Pass 1 builds every function alone (its size decides inlining);
     * pass 2 rebuilds them with small callees inlined. */
    for(int i=0;i<all_functions.n;i++){Function *f=all_functions.v[i];ssa_building=true;ssa_current=f;f->ssa=ssa_build(f,false);ssa_building=false;ssa_current=NULL;if(f->ssa){S=f->ssa;f->ssa_size=ssa_count_live();S=NULL;}}
    for(int i=0;i<all_functions.n;i++){
        Function *f=all_functions.v[i];
        if(!f->ssa||((SsaFunction*)f->ssa)->inline_only)continue;ssa_building=true;ssa_current=f;SsaFunction *g=ssa_build(f,true);ssa_building=false;ssa_current=NULL;if(g)f->ssa=g;
    }
    for(int i=0;i<all_functions.n;i++){Function *f=all_functions.v[i];if(f->ssa&&((SsaFunction*)f->ssa)->inline_only)f->ssa=NULL;}
    bool dump=getenv("ASSIS_SSA_DUMP")!=NULL;
    for(int i=0;i<all_functions.n;i++){
        Function *f=all_functions.v[i];if(!f->ssa)continue;S=f->ssa;
        /* The ARM64 emitter covers a subset of the values: the rest of the
         * function stays with the accumulator emitter. */
        if(target_arm64&&!ssa_arm64_supported()){if(getenv("ASSIS_SSA_WHY"))fprintf(stderr,"ssa: %s fica no gerador acumulador (ARM64)\n",f->t->text);f->ssa=NULL;S=NULL;continue;}
        ssa_allocate();
        if(ssa_frame_bytes()>=4096){f->ssa=NULL;S=NULL;continue;}
        S=NULL;if(dump)ssa_dump(f);
    }
}
