/* SSA backend for x86_64 (Linux, Windows and macOS x64).
 *
 * Built from the typed backend IR (backend_ir.h), never from the AST. A
 * function enters the SSA path only when every construct it uses is covered;
 * the builder bails out (longjmp) on anything else and the function keeps the
 * accumulator emitter of backend_emit.h. Both kinds of functions call each
 * other freely: an SSA function has two entries, the stack ABI entry used by
 * the old emitter, function pointers and the program entry, and an internal
 * register entry (arguments in RDI, RSI, R8, R9, R10, R11) used by SSA callers.
 *
 * Pipeline per function:
 *   1. construction (Braun et al. 2013) directly from backend blocks, with
 *      small callees inlined *before* register allocation, short-circuit
 *      conditions lowered to control flow and local constant folding;
 *   2. trivial phi removal, dead code removal and critical edge splitting;
 *   3. liveness over the emission order and linear scan allocation over
 *      RBX, R12-R14 (callee-saved) and RSI, RDI, R8-R11 (caller-saved);
 *      values live across a call only use callee-saved registers or a slot;
 *   4. emission with compare/branch fusion and loop rotation.
 *
 * Semantics kept from the accumulator emitter: modular int arithmetic, the
 * same trap reasons and sites (division by zero 2/8, shift 3, missing return
 * 7, stack 11), left-to-right evaluation, lazy && and ||. RAX, RCX and RDX are
 * scratch registers and are never allocated. R15 stays the runtime state.
 * Disabled with --no-opt, --symbols, --no-ssa, ARM64 and page targets. */
#include <setjmp.h>
enum { SV_CONST,SV_PARAM,SV_PHI,SV_BIN,SV_NEG,SV_NOT,SV_LNOT,SV_CALL,SV_PRINT,SV_STR };
enum { ST_INT,ST_BOOL,ST_VOID,ST_STR };
enum { SJ_NONE,SJ_JUMP,SJ_BRANCH,SJ_RET,SJ_TRAP };
typedef struct {int *v,n,cap;} IntVec;
static void ipush(IntVec *x,int value){
    if(x->n==x->cap){x->cap=x->cap?x->cap*2:8;x->v=realloc(x->v,(size_t)x->cap*sizeof(int));if(!x->v)fatal("memória insuficiente");}
    x->v[x->n++]=value;
}
typedef struct {
    int kind,op,type,block,replaced,reg,slot,uses,a,b,nargs,pos,start,end;
    int *args;uint64_t imm;Function *callee;Token *site;const char *text;size_t length;
    bool fused,dead,crosses;
} SsaValue;
typedef struct {
    IntVec insts,phis,preds,defs,incomplete_var,incomplete_phi;
    int succ[2],nsucc,term,cond,ret,label,start,end;Token *site;
    bool sealed,reachable;uint64_t *live_in,*live_out;
} SsaBlock;
typedef struct {
    Function *source;Vec values,blocks;IntVec order,var_types;
    int entry,params[6],nparams,slots,result_type;unsigned saved;bool leaf;
} SsaFunction;
typedef struct SsaFrame {
    struct SsaFrame *parent;Function *fn;BackendFunction *bf;Var **vars;int *index;int nvars;
    int *map,body,cont,result_var,depth;
} SsaFrame;
static SsaFunction *S;
static jmp_buf ssa_escape;
static bool ssa_disabled,ssa_inlining;
static int ssa_inline_budget;
static void ssa_bail(void){longjmp(ssa_escape,1);}
static SsaValue *SV(int id){return S->values.v[id];}
static SsaBlock *SB(int id){return S->blocks.v[id];}
static int ssa_type_of(Type t){
    if(t.depth)ssa_bail();
    if(t.kind==TY_I64)return ST_INT;
    if(t.kind==TY_BOOL)return ST_BOOL;
    if(t.kind==TY_VOID)return ST_VOID;
    ssa_bail();return ST_VOID;
}
static int ssa_new(int kind,int type,int block){
    if(S->values.n>=20000)ssa_bail();
    SsaValue *v=mem(sizeof(*v));v->kind=kind;v->type=type;v->block=block;v->replaced=-1;v->reg=-1;v->slot=-1;v->a=v->b=-1;
    int id=S->values.n;push(&S->values,v);
    if(block>=0)ipush(kind==SV_PHI?&SB(block)->phis:&SB(block)->insts,id);
    return id;
}
static int ssa_const(int type,uint64_t bits){int v=ssa_new(SV_CONST,type,-1);SV(v)->imm=type==ST_BOOL?!!bits:bits;return v;}
static bool ssa_is_const(int v,uint64_t *bits){if(SV(v)->kind!=SV_CONST)return false;if(bits)*bits=SV(v)->imm;return true;}
static int ssa_block(void){
    if(S->blocks.n>=8000)ssa_bail();
    SsaBlock *b=mem(sizeof(*b));b->cond=b->ret=-1;b->label=-1;push(&S->blocks,b);return S->blocks.n-1;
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
    for(int i=0;i<F->nvars;i++)if(F->vars[i]==local){if(F->index[i]<0)F->index[i]=ssa_new_var(ssa_type_of(local->ty));return F->index[i];}
    ssa_bail();return -1;
}
/* ---- construction of values ---- */
static bool ssa_compare(int op){return op==T_EQ||op==T_NE||op=='<'||op==T_LE||op=='>'||op==T_GE;}
static bool ssa_fold(int op,uint64_t a,uint64_t b,uint64_t *out){
    int64_t sa=(int64_t)a,sb=(int64_t)b;
    switch(op){
    case '+':*out=a+b;return true;case '-':*out=a-b;return true;case '*':*out=a*b;return true;
    case '&':*out=a&b;return true;case '|':*out=a|b;return true;case '^':*out=a^b;return true;
    case '/':if(!b)return false;*out=sb==-1?0-a:(uint64_t)(sa/sb);return true;
    case '%':if(!b)return false;*out=sb==-1?0:(uint64_t)(sa%sb);return true;
    case T_SHL:if(b>63)return false;*out=a<<b;return true;
    case T_SHR:if(b>63)return false;*out=(uint64_t)(sa<0?~(~sa>>b):sa>>b);return true;
    case T_EQ:*out=a==b;return true;case T_NE:*out=a!=b;return true;
    case '<':*out=sa<sb;return true;case T_LE:*out=sa<=sb;return true;
    case '>':*out=sa>sb;return true;case T_GE:*out=sa>=sb;return true;
    default:return false;
    }
}
static int ssa_binary(int op,int type,int a,int b,Token *site,int block){
    uint64_t x,y,folded;bool ca=ssa_is_const(a,&x),cb=ssa_is_const(b,&y);
    if(ca&&cb&&ssa_fold(op,x,y,&folded))return ssa_const(type,folded);
    if(cb&&type==ST_INT){
        if(y==0&&(op=='+'||op=='-'||op=='|'||op=='^'||op==T_SHL||op==T_SHR))return a;
        if(y==1&&(op=='*'||op=='/'))return a;
        if(y==0&&(op=='*'||op=='&'))return b;
    }
    if(ca&&type==ST_INT){if(x==0&&(op=='+'||op=='|'||op=='^'))return b;if(x==1&&op=='*')return b;}
    int v=ssa_new(SV_BIN,type,block);SV(v)->op=op;SV(v)->a=a;SV(v)->b=b;SV(v)->site=site;return v;
}
static int ssa_unary(int kind,int type,int a,int block){
    uint64_t x;
    if(ssa_is_const(a,&x))return ssa_const(type,kind==SV_NEG?0-x:kind==SV_NOT?~x:!x);
    int v=ssa_new(kind,type,block);SV(v)->a=a;return v;
}
static void ssa_branch(int block,int cond,int yes,int no){
    uint64_t bits;if(ssa_is_const(cond,&bits)){ssa_jump(block,bits?yes:no);return;}
    SsaBlock *b=SB(block);b->term=SJ_BRANCH;b->cond=cond;ssa_edge(block,yes);ssa_edge(block,no);
}
static int ssa_value(SsaFrame *F,BackendValue *v,int *cur);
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
    int c=ssa_scalar(F,e,&cur);ssa_branch(cur,c,yes,no);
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
    int c=ssa_value(F,v,&cur);ssa_branch(cur,c,yes,no);
}
/* A lazy && / || used as a value: both arms write a temporary variable. */
static int ssa_logic_join(int tmp,int yes,int no,int *cur){
    int join=ssa_block();
    ssa_start(yes);ssa_write(tmp,yes,ssa_const(ST_BOOL,1));ssa_jump(yes,join);
    ssa_start(no);ssa_write(tmp,no,ssa_const(ST_BOOL,0));ssa_jump(no,join);
    ssa_start(join);*cur=join;return ssa_read(tmp,join);
}
static bool ssa_can_inline(SsaFrame *F,Function *callee){
    if(!ssa_inlining||!callee->ssa||callee->ssa_size>48||F->depth>=3||ssa_inline_budget<=0)return false;
    for(SsaFrame *f=F;f;f=f->parent)if(f->fn==callee)return false;
    return true;
}
static void ssa_frame_init(SsaFrame *F,Function *fn){
    F->fn=fn;F->bf=backend_function(fn);F->nvars=fn->params.n+fn->vars.n;
    F->vars=mem((size_t)(F->nvars?F->nvars:1)*sizeof(Var*));F->index=mem((size_t)(F->nvars?F->nvars:1)*sizeof(int));
    for(int i=0;i<fn->params.n;i++)F->vars[i]=fn->params.v[i];
    for(int i=0;i<fn->vars.n;i++)F->vars[fn->params.n+i]=fn->vars.v[i];
    for(int i=0;i<F->nvars;i++)F->index[i]=-1;
    F->result_var=-1;F->cont=-1;
}
static int ssa_call(SsaFrame *F,Function *callee,int n,int *args,int type,Token *site,int *cur){
    if(callee->owner||callee->callback||ssa_type_of(callee->result)!=type)ssa_bail();
    if(callee->params.n!=n)ssa_bail();
    if(ssa_can_inline(F,callee)){
        SsaFrame G={0};ssa_frame_init(&G,callee);G.parent=F;G.depth=F->depth+1;ssa_inline_budget-=callee->ssa_size;
        for(int i=0;i<n;i++)ssa_write(ssa_var(&G,callee->params.v[i]),*cur,args[i]);
        if(type!=ST_VOID)G.result_var=ssa_new_var(type);
        G.cont=ssa_block();ssa_translate(&G,G.bf,*cur);
        ssa_start(G.cont);*cur=G.cont;
        return type!=ST_VOID?ssa_read(G.result_var,G.cont):-1;
    }
    int v=ssa_new(SV_CALL,type,*cur);SsaValue *c=SV(v);c->callee=callee;c->site=site;c->nargs=n;c->args=mem((size_t)(n?n:1)*sizeof(int));
    for(int i=0;i<n;i++)c->args[i]=args[i];
    S->leaf=false;return v;
}
static int ssa_cast(int op,int type,int a,int block){
    int from=SV(a)->type;
    if(op==T_I64&&type==ST_INT)return a;
    if(op==T_BOOL&&type==ST_BOOL)return from==ST_BOOL?a:ssa_binary(T_NE,ST_BOOL,a,ssa_const(ST_INT,0),NULL,block);
    ssa_bail();return -1;
}
static int ssa_check_binary(int op,int type,int a,int b){
    int ta=SV(a)->type,tb=SV(b)->type;
    if(ta!=tb)ssa_bail();
    if(ssa_compare(op)){if(type!=ST_BOOL||(ta==ST_BOOL&&op!=T_EQ&&op!=T_NE))ssa_bail();}
    else if(type!=ta||(ta==ST_BOOL&&op!='&'&&op!='|'&&op!='^'))ssa_bail();
    return 0;
}
static int ssa_scalar(SsaFrame *F,IRExpr *e,int *cur){
    int type=ssa_type_of(e->type);
    switch(e->kind){
    case IV_CONSTANT:return ssa_const(type,e->value);
    case IV_LOCAL:return ssa_read(ssa_var(F,e->local),*cur);
    case IV_UNARY:{
        int a=ssa_scalar(F,e->a,cur);if(SV(a)->type!=type)ssa_bail();
        if(e->op=='+')return a;if(e->op=='-'&&type==ST_INT)return ssa_unary(SV_NEG,type,a,*cur);
        if(e->op=='~'&&type==ST_INT)return ssa_unary(SV_NOT,type,a,*cur);if(e->op=='!'&&type==ST_BOOL)return ssa_unary(SV_LNOT,type,a,*cur);
        ssa_bail();return -1;
    }
    case IV_BINARY:{
        if(e->op==T_AND||e->op==T_OR){
            if(type!=ST_BOOL)ssa_bail();int tmp=ssa_new_var(ST_BOOL),yes=ssa_block(),no=ssa_block();
            ssa_cond_scalar(F,e,*cur,yes,no);return ssa_logic_join(tmp,yes,no,cur);
        }
        int a=ssa_scalar(F,e->a,cur),b=ssa_scalar(F,e->b,cur);ssa_check_binary(e->op,type,a,b);
        return ssa_binary(e->op,type,a,b,e->site,*cur);
    }
    case IV_CAST:{int a=ssa_scalar(F,e->a,cur);return ssa_cast(e->op,type,a,*cur);}
    case IV_CALL:{
        int n=e->arguments.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
        for(int i=0;i<n;i++)args[i]=ssa_scalar(F,e->arguments.v[i],cur);
        int v=ssa_call(F,e->callee,n,args,type,e->site,cur);free(args);return v;
    }
    default:ssa_bail();return -1;
    }
}
static int ssa_value(SsaFrame *F,BackendValue *v,int *cur){
    if(v->temp)ssa_bail();
    switch(v->kind){
    case BV_SCALAR:return ssa_scalar(F,v->scalar,cur);
    case BV_CONSTANT:return ssa_const(ssa_type_of(v->type),v->bits);
    case BV_LOCAL:return ssa_read(ssa_var(F,v->local),*cur);
    case BV_UNARY:{
        int type=ssa_type_of(v->type),a=ssa_value(F,v->a,cur);if(SV(a)->type!=type)ssa_bail();
        if(v->op=='+')return a;if(v->op=='-'&&type==ST_INT)return ssa_unary(SV_NEG,type,a,*cur);
        if(v->op=='~'&&type==ST_INT)return ssa_unary(SV_NOT,type,a,*cur);if(v->op=='!'&&type==ST_BOOL)return ssa_unary(SV_LNOT,type,a,*cur);
        ssa_bail();return -1;
    }
    case BV_BINARY:{
        int type=ssa_type_of(v->type);
        if(ssa_logic_value(v)){
            if(type!=ST_BOOL)ssa_bail();int tmp=ssa_new_var(ST_BOOL),yes=ssa_block(),no=ssa_block();
            ssa_cond_value(F,v,*cur,yes,no);return ssa_logic_join(tmp,yes,no,cur);
        }
        int a=ssa_value(F,v->a,cur),b=ssa_value(F,v->b,cur);ssa_check_binary(v->op,type,a,b);
        return ssa_binary(v->op,type,a,b,v->site,*cur);
    }
    case BV_COND:{
        int type=ssa_type_of(v->type);if(type==ST_VOID)ssa_bail();
        int tmp=ssa_new_var(type),yes=ssa_block(),no=ssa_block(),join=ssa_block();
        ssa_cond_value(F,v->a,*cur,yes,no);
        int at=yes;ssa_start(yes);int x=ssa_value(F,v->b,&at);if(SV(x)->type!=type)ssa_bail();ssa_write(tmp,at,x);ssa_jump(at,join);
        at=no;ssa_start(no);int y=ssa_value(F,v->c,&at);if(SV(y)->type!=type)ssa_bail();ssa_write(tmp,at,y);ssa_jump(at,join);
        ssa_start(join);*cur=join;return ssa_read(tmp,join);
    }
    case BV_CAST:{
        if(v->arguments.n!=1)ssa_bail();
        int type=ssa_type_of(v->type),a=ssa_value(F,v->a,cur);return ssa_cast(v->op,type,a,*cur);
    }
    case BV_CALL:{
        if(v->mode!=BC_DIRECT||!v->callee)ssa_bail();
        int type=ssa_type_of(v->type),n=v->arguments.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
        for(int i=0;i<n;i++){args[i]=ssa_value(F,v->arguments.v[i],cur);if(SV(args[i])->type!=ssa_type_of(((Var*)v->callee->params.v[i])->ty))ssa_bail();}
        int r=ssa_call(F,v->callee,n,args,type,v->site,cur);free(args);return r;
    }
    default:ssa_bail();return -1;
    }
}
static void ssa_instruction(SsaFrame *F,BackendInstruction *op,int *cur){
    switch(op->kind){
    case BI_SITE:case BI_SCOPE_BEGIN:case BI_SCOPE_END:return;
    case BI_STORE_LOCAL:{
        int var=ssa_var(F,op->local),x=ssa_value(F,op->value,cur);
        if(SV(x)->type!=S->var_types.v[var])ssa_bail();ssa_write(var,*cur,x);return;
    }
    case BI_EVAL:{
        if(op->value->kind==BV_CALL||(op->value->kind==BV_SCALAR&&op->value->scalar->kind==IV_CALL)){
            /* A call statement may return void. */
            BackendValue *v=op->value;
            if(v->kind==BV_SCALAR){int r=ssa_scalar(F,v->scalar,cur);(void)r;return;}
            if(v->mode!=BC_DIRECT||!v->callee||v->temp)ssa_bail();
            int n=v->arguments.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
            for(int i=0;i<n;i++){args[i]=ssa_value(F,v->arguments.v[i],cur);if(SV(args[i])->type!=ssa_type_of(((Var*)v->callee->params.v[i])->ty))ssa_bail();}
            ssa_call(F,v->callee,n,args,ssa_type_of(v->callee->result),v->site,cur);free(args);return;
        }
        ssa_value(F,op->value,cur);return;
    }
    case BI_SAVE_RETURN:{
        if(op->preserve)ssa_bail();
        if(op->value){int x=ssa_value(F,op->value,cur);if(F->result_var<0||SV(x)->type!=S->var_types.v[F->result_var])ssa_bail();ssa_write(F->result_var,*cur,x);}
        return;
    }
    case BI_PRINT:{
        int n=op->values.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
        for(int i=0;i<n;i++){
            BackendValue *v=op->values.v[i];
            if(v->kind==BV_STRING){args[i]=ssa_new(SV_STR,ST_STR,-1);SV(args[i])->text=v->text;SV(args[i])->length=v->length;}
            else{args[i]=ssa_value(F,v,cur);if(SV(args[i])->type==ST_VOID)ssa_bail();}
        }
        int p=ssa_new(SV_PRINT,ST_VOID,*cur);SV(p)->op=op->op;SV(p)->args=args;SV(p)->nargs=n;S->leaf=false;return;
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
            if(b->return_saved)ssa_bail();
            if(F->parent)ssa_jump(cur,F->cont);
            else{SB(cur)->term=SJ_RET;SB(cur)->ret=F->result_var>=0?ssa_read(F->result_var,cur):-1;}
            break;
        case BT_TAIL:{
            int n=b->arguments.n;int *args=mem((size_t)(n?n:1)*sizeof(int));
            for(int k=0;k<n;k++)args[k]=ssa_value(F,b->arguments.v[k],&cur);
            for(int k=0;k<n;k++){int var=ssa_var(F,bf->source->params.v[k]);if(SV(args[k])->type!=S->var_types.v[var])ssa_bail();ssa_write(var,cur,args[k]);}
            free(args);ssa_jump(cur,F->body);break;
        }
        case BT_TRAP:case BT_UNREACHABLE:SB(cur)->term=SJ_TRAP;SB(cur)->site=b->site;break;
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
    if(v->kind!=SV_BIN)return false;
    if(v->op=='/'||v->op=='%')return !ssa_is_const(v->b,&bits)||!bits;
    if(v->op==T_SHL||v->op==T_SHR)return !ssa_is_const(v->b,&bits)||bits>63;
    return false;
}
static bool ssa_pure(SsaValue *v){return v->kind!=SV_CALL&&v->kind!=SV_PRINT&&!ssa_traps(v);}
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
static void ssa_cleanup(void){
    bool changed=true;
    while(changed){
        changed=false;
        for(int i=0;i<S->values.n;i++){
            SsaValue *v=SV(i);if(v->kind!=SV_PHI||v->replaced>=0||!SB(v->block)->reachable)continue;
            int same=-1;bool trivial=true;
            for(int k=0;k<v->nargs;k++){int a=ssa_resolve(v->args[k]);if(a==i||a==same)continue;if(same>=0){trivial=false;break;}same=a;}
            if(!trivial)continue;
            v->replaced=same>=0?same:ssa_const(v->type,0);changed=true;
        }
    }
    for(int i=0;i<S->values.n;i++){
        SsaValue *v=SV(i);v->a=ssa_resolve(v->a);v->b=ssa_resolve(v->b);for(int k=0;k<v->nargs;k++)v->args[k]=ssa_resolve(v->args[k]);
    }
    for(int i=0;i<S->blocks.n;i++){
        SsaBlock *b=SB(i);b->cond=ssa_resolve(b->cond);b->ret=ssa_resolve(b->ret);
        int n=0;for(int k=0;k<b->phis.n;k++)if(SV(b->phis.v[k])->replaced<0)b->phis.v[n++]=b->phis.v[k];b->phis.n=n;
    }
    /* Dead code: pure values without uses, iterated through their operands. */
    for(int i=0;i<S->values.n;i++)SV(i)->uses=0;
    IntVec ops={0};
    for(int i=0;i<S->blocks.n;i++){
        SsaBlock *b=SB(i);if(!b->reachable)continue;
        IntVec *lists[2]={&b->phis,&b->insts};
        for(int l=0;l<2;l++)for(int k=0;k<lists[l]->n;k++){ssa_operands(SV(lists[l]->v[k]),&ops);for(int j=0;j<ops.n;j++)SV(ops.v[j])->uses++;}
        if(b->cond>=0)SV(b->cond)->uses++;if(b->ret>=0)SV(b->ret)->uses++;
    }
    IntVec work={0};
    for(int i=0;i<S->values.n;i++){SsaValue *v=SV(i);if(v->block>=0&&SB(v->block)->reachable&&v->replaced<0&&!v->uses&&ssa_pure(v))ipush(&work,i);}
    while(work.n){
        int id=work.v[--work.n];SsaValue *v=SV(id);if(v->dead)continue;v->dead=true;
        ssa_operands(v,&ops);for(int j=0;j<ops.n;j++){SsaValue *o=SV(ops.v[j]);if(--o->uses==0&&o->block>=0&&ssa_pure(o)&&!o->dead)ipush(&work,ops.v[j]);}
    }
    free(work.v);free(ops.v);
    for(int i=0;i<S->blocks.n;i++){
        SsaBlock *b=SB(i);IntVec *lists[2]={&b->phis,&b->insts};
        for(int l=0;l<2;l++){int n=0;for(int k=0;k<lists[l]->n;k++)if(!SV(lists[l]->v[k])->dead)lists[l]->v[n++]=lists[l]->v[k];lists[l]->n=n;}
    }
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
    if(f->foreign||f->callback||f->owner||f->params.n>6)return NULL;
    SsaFunction *volatile g=mem(sizeof(*g));SsaFunction *volatile outer=S;S=g;g->source=f;g->leaf=true;
    ssa_inlining=inlining;ssa_inline_budget=400;
    if(setjmp(ssa_escape)){S=outer;return NULL;}
    g->result_type=ssa_type_of(f->result);
    SsaFrame F={0};ssa_frame_init(&F,f);
    g->entry=ssa_block();ssa_start(g->entry);SB(g->entry)->sealed=true;
    for(int i=0;i<f->params.n;i++){
        Var *p=f->params.v[i];if(inline_type(p->ty))ssa_bail();
        int var=ssa_var(&F,p),v=ssa_new(SV_PARAM,S->var_types.v[var],g->entry);SV(v)->imm=(uint64_t)i;g->params[i]=v;ssa_write(var,g->entry,v);
    }
    g->nparams=f->params.n;
    if(g->result_type!=ST_VOID)F.result_var=ssa_new_var(g->result_type);
    ssa_translate(&F,F.bf,g->entry);
    ssa_seal_all();ssa_cleanup();
    S=outer;return g;
}
/* ---- liveness and linear scan ---- */
static const int ssa_arg_regs[6]={7,6,8,9,10,11};           /* RDI RSI R8 R9 R10 R11 */
static const int ssa_callee_regs[4]={3,12,13,14};            /* RBX R12 R13 R14 */
static const int ssa_any_regs[10]={6,7,8,9,10,11,3,12,13,14};
static bool ssa_needs_location(SsaValue *v){return v->kind!=SV_CONST&&v->kind!=SV_STR&&!v->fused&&v->type!=ST_VOID&&v->uses>0&&!v->dead;}
static void ssa_use(int value,int pos){SsaValue *v=SV(value);if(pos>v->end)v->end=pos;if(pos<v->start)v->start=pos;}
static void ssa_allocate(void){
    int nv=S->values.n,words=(nv+63)/64;IntVec ops={0};
    /* Fused compares: the only use is the branch of their own block, last. */
    for(int j=0;j<S->order.n;j++){
        SsaBlock *b=SB(S->order.v[j]);if(b->term!=SJ_BRANCH||!b->insts.n)continue;
        int last=b->insts.v[b->insts.n-1];SsaValue *c=SV(last);
        if(last==b->cond&&c->kind==SV_BIN&&ssa_compare(c->op)&&c->uses==1)c->fused=true;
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
        int tail[2]={b->cond,b->ret};
        for(int t=0;t<2;t++){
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
    /* One conservative interval per value over the emission order. */
    for(int i=0;i<nv;i++){SsaValue *v=SV(i);v->start=INT_MAX;v->end=-1;}
    for(int j=0;j<S->order.n;j++){
        int id=S->order.v[j];SsaBlock *b=SB(id);
        for(int k=0;k<b->phis.n;k++)ssa_use(b->phis.v[k],b->start);
        for(int k=0;k<b->insts.n;k++){
            SsaValue *v=SV(b->insts.v[k]);ssa_use(b->insts.v[k],v->pos);
            ssa_operands(v,&ops);for(int o=0;o<ops.n;o++)ssa_use(ops.v[o],v->fused?b->end:v->pos);
        }
        if(b->cond>=0)ssa_use(b->cond,b->end);if(b->ret>=0)ssa_use(b->ret,b->end);
        for(int s=0;s<b->nsucc;s++){
            SsaBlock *t=SB(b->succ[s]);for(int p=0;p<t->preds.n;p++)if(t->preds.v[p]==id)for(int k=0;k<t->phis.n;k++)ssa_use(SV(t->phis.v[k])->args[p],b->end);
        }
        for(int i=0;i<nv;i++){if(SSA_HAS(b->live_in,i))ssa_use(i,b->start);if(SSA_HAS(b->live_out,i))ssa_use(i,b->end);}
    }
    IntVec calls={0};
    for(int j=0;j<S->order.n;j++){SsaBlock *b=SB(S->order.v[j]);for(int k=0;k<b->insts.n;k++){SsaValue *v=SV(b->insts.v[k]);if(v->kind==SV_CALL||v->kind==SV_PRINT)ipush(&calls,v->pos);}}
    IntVec list={0};
    for(int i=0;i<nv;i++){
        SsaValue *v=SV(i);if(!ssa_needs_location(v)||v->block<0||!SB(v->block)->reachable)continue;
        for(int c=0;c<calls.n;c++)if(v->start<calls.v[c]&&calls.v[c]<v->end){v->crosses=true;break;}
        ipush(&list,i);
    }
    /* Sort by start (insertion sort keeps it simple; lists are small). */
    for(int i=1;i<list.n;i++){int x=list.v[i],j=i-1;while(j>=0&&SV(list.v[j])->start>SV(x)->start){list.v[j+1]=list.v[j];j--;}list.v[j+1]=x;}
    IntVec active={0};int owner[16];for(int r=0;r<16;r++)owner[r]=-1;
    /* Test knob: ASSIS_SSA_REGS=n shrinks the pools to exercise spilling. */
    const char *limit_text=getenv("ASSIS_SSA_REGS");int limit=limit_text?atoi(limit_text):10;if(limit<0)limit=0;
    for(int i=0;i<list.n;i++){
        int id=list.v[i];SsaValue *cur=SV(id);
        int n=0;for(int k=0;k<active.n;k++){SsaValue *a=SV(active.v[k]);if(a->end<=cur->start)owner[a->reg]=-1;else active.v[n++]=active.v[k];}active.n=n;
        const int *pool=cur->crosses?ssa_callee_regs:ssa_any_regs;int size=cur->crosses?4:10,reg=-1;if(size>limit)size=limit;
        /* Hint: share the register of a phi this value feeds, or of an operand of this phi. */
        if(cur->kind==SV_PHI){for(int k=0;k<cur->nargs&&reg<0;k++){int r=SV(cur->args[k])->reg;for(int p=0;p<size;p++)if(pool[p]==r&&owner[r]<0)reg=r;}}
        for(int p=0;p<size&&reg<0;p++)if(owner[pool[p]]<0)reg=pool[p];
        if(reg<0){
            int victim=-1;
            for(int k=0;k<active.n;k++){SsaValue *a=SV(active.v[k]);bool fits=false;for(int p=0;p<size;p++)if(pool[p]==a->reg)fits=true;if(fits&&(victim<0||a->end>SV(victim)->end))victim=active.v[k];}
            if(victim>=0&&SV(victim)->end>cur->end){
                reg=SV(victim)->reg;SV(victim)->reg=-1;SV(victim)->slot=S->slots++;
                int m=0;for(int k=0;k<active.n;k++)if(active.v[k]!=victim)active.v[m++]=active.v[k];active.n=m;
            }else{cur->slot=S->slots++;continue;}
        }
        cur->reg=reg;owner[reg]=id;ipush(&active,id);
    }
    /* A phi operand defined in a block that only feeds the phi prefers its register:
     * handled above; record callee-saved registers actually used. */
    for(int i=0;i<nv;i++){SsaValue *v=SV(i);if(v->reg>=0)for(int r=0;r<4;r++)if(v->reg==ssa_callee_regs[r])S->saved|=1u<<r;}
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
static void ssa_load(int reg,int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_CONST)x_imm(reg,v->imm);
    else if(v->reg>=0)x_mov(reg,v->reg);
    else if(v->slot>=0)x_rm(0x8b,reg,v->slot);
    else fatal("SSA: valor sem posição");
}
static void ssa_store(int value,int reg){
    SsaValue *v=SV(value);if(!ssa_needs_location(v))return;
    if(v->reg>=0)x_mov(v->reg,reg);else x_rm(0x89,reg,v->slot);
}
static void ssa_push(int value){
    SsaValue *v=SV(value);
    if(v->kind==SV_STR){load_label(string_label(v->text,v->length));INS(0x50);return;}
    if(v->kind==SV_CONST&&x_fits32(v->imm)){u8(&code,0x68);u32(&code,(uint32_t)v->imm);return;}
    if(v->kind!=SV_CONST&&v->reg<0){u8(&code,0xff);u8(&code,0xb5);u32(&code,(uint32_t)ssa_disp(v->slot));return;}
    if(v->kind!=SV_CONST){x_push(v->reg);return;}
    ssa_load(RAX,value);INS(0x50);
}
/* Apply `dst op= b` for + - & | ^ * and cmp. */
static void ssa_apply(int op,int dst,int b){
    SsaValue *v=SV(b);static const unsigned ext_of[]={0,5,4,1,6,7};
    int k=op=='+'?0:op=='-'?1:op=='&'?2:op=='|'?3:op=='^'?4:op=='*'?-1:5;
    if(k<0){
        if(v->kind==SV_CONST&&x_fits32(v->imm)){u8(&code,0x48|(dst>=8?5:0));u8(&code,0x69);u8(&code,0xc0|((unsigned)(dst&7)<<3)|(unsigned)(dst&7));u32(&code,(uint32_t)v->imm);return;}
        int src=v->kind==SV_CONST||v->reg<0?(ssa_load(RCX,b),RCX):v->reg;
        u8(&code,0x48|(dst>=8?4:0)|(src>=8?1:0));u8(&code,0x0f);u8(&code,0xaf);u8(&code,0xc0|((unsigned)(dst&7)<<3)|(unsigned)(src&7));return;
    }
    static const unsigned rr[]={0x01,0x29,0x21,0x09,0x31,0x39};
    if(v->kind==SV_CONST&&x_fits32(v->imm)){x_op_imm(ext_of[k],dst,v->imm);return;}
    if(v->kind==SV_CONST){ssa_load(RCX,b);x_rr(rr[k],dst,RCX);return;}
    if(v->reg>=0)x_rr(rr[k],dst,v->reg);else x_rm(rr[k]+2,dst,v->slot);
}
static unsigned ssa_cc(int op){return op==T_EQ?4:op==T_NE?5:op=='<'?0xc:op==T_LE?0xe:op=='>'?0xf:0xd;}
static unsigned ssa_swap_cc(unsigned cc){return cc==0xc?0xf:cc==0xf?0xc:cc==0xe?0xd:cc==0xd?0xe:cc;}
/* Emit the flags of a compare and return its condition code. */
static unsigned ssa_emit_compare(SsaValue *c){
    int a=c->a,b=c->b;unsigned cc=ssa_cc(c->op);
    if(SV(a)->kind==SV_CONST&&SV(b)->kind!=SV_CONST){int t=a;a=b;b=t;cc=ssa_swap_cc(cc);}
    int left=SV(a)->kind!=SV_CONST&&SV(a)->reg>=0?SV(a)->reg:(ssa_load(RAX,a),RAX);
    ssa_apply(T_EQ,left,b);return cc;
}
static int ssa_order_index(int block){for(int j=0;j<S->order.n;j++)if(S->order.v[j]==block)return j;return -1;}
/* Parallel move with RAX as the cycle temporary and RCX for memory copies. */
typedef struct {int dst_reg,dst_slot,src;int src_reg;} SsaMove;
static int ssa_move_src_reg(SsaMove *m){if(m->src_reg>=0)return m->src_reg;SsaValue *v=SV(m->src);return v->kind==SV_CONST?-1:v->reg;}
static int ssa_move_src_slot(SsaMove *m){if(m->src_reg>=0)return -1;SsaValue *v=SV(m->src);return v->kind==SV_CONST?-1:v->reg>=0?-1:v->slot;}
static void ssa_emit_move(SsaMove *m){
    int sr=ssa_move_src_reg(m),ss=ssa_move_src_slot(m);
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
static void ssa_parallel(SsaMove *moves,int n){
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
            ssa_emit_move(&moves[i]);done[i]=true;left--;progress=true;
        }
        if(progress||!left)continue;
        /* Every pending destination is still read: save one in RAX. */
        for(int i=0;i<n;i++){
            if(done[i])continue;SsaMove *d=&moves[i];
            if(d->dst_reg>=0)x_mov(RAX,d->dst_reg);else x_rm(0x8b,RAX,d->dst_slot);
            for(int j=0;j<n;j++)if(!done[j]&&ssa_move_reads(&moves[j],d)){moves[j].src_reg=RAX;}
            break;
        }
    }
    free(done);
}
static void ssa_phi_moves(int from,int to){
    SsaBlock *t=SB(to);if(!t->phis.n)return;int index=-1;for(int p=0;p<t->preds.n;p++)if(t->preds.v[p]==from)index=p;
    if(index<0)fatal("SSA: aresta sem predecessor");
    SsaMove *moves=mem((size_t)t->phis.n*sizeof(*moves));int n=0;
    for(int k=0;k<t->phis.n;k++){
        SsaValue *phi=SV(t->phis.v[k]);if(!ssa_needs_location(phi))continue;
        SsaMove *m=&moves[n++];m->dst_reg=phi->reg;m->dst_slot=phi->reg>=0?-1:phi->slot;m->src=phi->args[index];m->src_reg=-1;
    }
    ssa_parallel(moves,n);free(moves);
}
static unsigned ssa_frame_bytes(void){
    unsigned saved=0;for(int r=0;r<4;r++)if(S->saved&(1u<<r))saved++;
    unsigned bytes=((unsigned)S->slots+saved)*8;return (bytes+15)&~15u;
}
static void ssa_epilogue(void){
    int index=S->slots;
    for(int r=0;r<4;r++)if(S->saved&(1u<<r)){x_rm(0x8b,ssa_callee_regs[r],index);index++;}
    INS(0xc9,0xc3);
}
static void ssa_emit_condition_branch(SsaBlock *b,int next){
    SsaValue *c=SV(b->cond);unsigned cc;
    if(c->fused)cc=ssa_emit_compare(c);
    else if(c->kind!=SV_CONST&&c->reg>=0){x_rr(0x85,c->reg,c->reg);cc=5;}
    else{ssa_load(RAX,b->cond);INS(0x48,0x85,0xc0);cc=5;}
    int yes=b->succ[0],no=b->succ[1];
    if(yes==next)branch_if(0x80|(cc^1),SB(no)->label);
    else{branch_if(0x80|cc,SB(yes)->label);if(no!=next)branch(SB(no)->label);}
}
static bool ssa_rotatable(SsaBlock *t){
    if(t->term!=SJ_BRANCH||t->insts.n>1)return false;
    if(t->insts.n==1&&!SV(t->insts.v[0])->fused)return false;
    return true;
}
static void ssa_emit_value(int id){
    SsaValue *v=SV(id);
    switch(v->kind){
    case SV_PARAM:case SV_PHI:case SV_CONST:case SV_STR:return;
    case SV_NEG:case SV_NOT:case SV_LNOT:{
        if(!ssa_needs_location(v))return;int w=v->reg>=0?v->reg:RAX;ssa_load(w,v->a);
        if(v->kind==SV_LNOT)x_op_imm(6,w,1);else x_unary(v->kind==SV_NEG?3:2,w);ssa_store(id,w);return;
    }
    case SV_BIN:{
        if(v->fused)return;
        int op=v->op;uint64_t k=0;bool constant=ssa_is_const(v->b,&k);
        if(ssa_compare(op)){
            if(!ssa_needs_location(v))return;unsigned cc=ssa_emit_compare(v);int w=v->reg>=0?v->reg:RAX;x_setcc(cc,w);ssa_store(id,w);return;
        }
        if(op=='/'||op=='%'){
            if(constant&&k){ssa_load(RAX,v->a);immediate_operation(op,k);ssa_store(id,RAX);return;}
            ssa_load(RCX,v->b);ssa_load(RAX,v->a);
            INS(0x48,0x85,0xc9);trap_if(0x84,op=='/'?2:8,v->site);
            int safe=new_label(),done=new_label();
            INS(0x48,0x83,0xf9,0xff);branch_if(0x85,safe);
            if(op=='/'){INS(0x48,0xf7,0xd8);}else{INS(0x31,0xc0);}branch(done);
            mark(safe,&code);INS(0x48,0x99,0x48,0xf7,0xf9);if(op=='%')movreg(RAX,RDX);mark(done,&code);
            ssa_store(id,RAX);return;
        }
        if(op==T_SHL||op==T_SHR){
            unsigned ext=op==T_SHL?4:7;
            if(constant&&k<64){if(!ssa_needs_location(v))return;int w=v->reg>=0?v->reg:RAX;ssa_load(w,v->a);x_shift_imm(ext,w,(unsigned)k);ssa_store(id,w);return;}
            ssa_load(RCX,v->b);INS(0x48,0x83,0xf9,0x3f);trap_if(0x87,3,v->site);
            int w=v->reg>=0?v->reg:RAX;ssa_load(w,v->a);x_shift_cl(ext,w);ssa_store(id,w);return;
        }
        if(!ssa_needs_location(v))return;
        bool commutative=op=='+'||op=='*'||op=='&'||op=='|'||op=='^';
        SsaValue *b=SV(v->b);bool b_in_dst=v->reg>=0&&b->kind!=SV_CONST&&b->reg==v->reg;
        if(b_in_dst&&commutative){ssa_apply(op,v->reg,v->a);return;}
        int w=v->reg>=0&&!b_in_dst?v->reg:RAX;
        if(op=='*'&&constant&&x_fits32(k)&&SV(v->a)->kind!=SV_CONST&&SV(v->a)->reg>=0){
            int src=SV(v->a)->reg;
            u8(&code,0x48|(w>=8?4:0)|(src>=8?1:0));u8(&code,0x69);u8(&code,0xc0|((unsigned)(w&7)<<3)|(unsigned)(src&7));u32(&code,(uint32_t)k);
            ssa_store(id,w);return;
        }
        ssa_load(w,v->a);ssa_apply(op,w,v->b);ssa_store(id,w);return;
    }
    case SV_CALL:{
        Function *callee=v->callee;
        if(callee->ssa){
            SsaMove *moves=mem((size_t)(v->nargs?v->nargs:1)*sizeof(*moves));
            for(int i=0;i<v->nargs;i++){moves[i].dst_reg=ssa_arg_regs[i];moves[i].dst_slot=-1;moves[i].src=v->args[i];moves[i].src_reg=-1;}
            ssa_parallel(moves,v->nargs);free(moves);
            u8(&code,0xe8);fix(&code,callee->ssa_label,true);
        }else{
            for(int i=0;i<v->nargs;i++)ssa_push(v->args[i]);
            call_label(callee->label);clean_stack(v->nargs);
        }
        ssa_store(id,RAX);return;
    }
    case SV_PRINT:{
        int n=v->nargs;for(int i=0;i<n;i++)ssa_push(v->args[i]);
        for(int i=0;i<n;i++){
            if(i&&v->op!=T_WRITE){immediate(RDI,32);immediate(RSI,1);rt_call(RT_print_char);}
            int type=SV(v->args[i])->type;load_stack(RDI,(n-1-i)*8);immediate(RSI,1);
            rt_call(type==ST_STR?RT_print_str:type==ST_BOOL?RT_print_bool:RT_print_int);
        }
        clean_stack(n);if(v->op!=T_WRITE){immediate(RDI,10);immediate(RSI,1);rt_call(RT_print_char);}
        return;
    }
    default:fatal("SSA: opcode inválido");
    }
}
static void ssa_emit(Function *f){
    S=f->ssa;cold_active=true;
    unsigned bytes=ssa_frame_bytes();
    /* Stack ABI entry: arguments pushed left to right by the caller. */
    for(int i=0;i<S->nparams;i++){int reg=ssa_arg_regs[i];u8(&code,0x48|(reg>=8?4:0));u8(&code,0x8b);u8(&code,0x84|((unsigned)(reg&7)<<3));u8(&code,0x24);u32(&code,(uint32_t)(8+8*(S->nparams-1-i)));}
    mark(f->ssa_label,&code);
    INS(0x55,0x48,0x89,0xe5);
    movreg(RAX,RSP);INS(0x48,0x2d);u32(&code,bytes);INS(0x49,0x3b,0x47,0x68);trap_if(0x82,11,f->t);
    if(bytes){INS(0x48,0x81,0xec);u32(&code,bytes);}
    int index=S->slots;for(int r=0;r<4;r++)if(S->saved&(1u<<r)){x_rm(0x89,ssa_callee_regs[r],index);index++;}
    SsaMove moves[6];int n=0;
    for(int i=0;i<S->nparams;i++){
        SsaValue *p=SV(S->params[i]);if(!ssa_needs_location(p))continue;
        moves[n].dst_reg=p->reg;moves[n].dst_slot=p->reg>=0?-1:p->slot;moves[n].src=S->params[i];moves[n].src_reg=ssa_arg_regs[i];n++;
    }
    ssa_parallel(moves,n);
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
        case SJ_RET:if(b->ret>=0)ssa_load(RAX,b->ret);else{INS(0x31,0xc0);}ssa_epilogue();break;
        case SJ_TRAP:panic_at(7,b->site);break;
        default:fatal("SSA: bloco sem terminador");
        }
    }
    emit_cold_traps();cold_active=false;S=NULL;
}
static void ssa_dump(Function *f){
    SsaFunction *g=f->ssa;SsaFunction *outer=S;S=g;
    fprintf(stderr,"ssa %s: %d valores, %d blocos, %d slots\n",f->t->text,g->values.n,g->order.n,g->slots);
    for(int j=0;j<g->order.n;j++){
        SsaBlock *b=SB(g->order.v[j]);fprintf(stderr,"  b%d [%d..%d] preds",g->order.v[j],b->start,b->end);for(int p=0;p<b->preds.n;p++)fprintf(stderr," b%d",b->preds.v[p]);fputc('\n',stderr);
        IntVec *lists[2]={&b->phis,&b->insts};
        for(int l=0;l<2;l++)for(int k=0;k<lists[l]->n;k++){
            SsaValue *v=SV(lists[l]->v[k]);fprintf(stderr,"    v%d = k%d op%d a=%d b=%d imm=%lld reg=%d slot=%d [%d,%d]%s%s",lists[l]->v[k],v->kind,v->op,v->a,v->b,(long long)v->imm,v->reg,v->slot,v->start,v->end,v->fused?" fused":"",v->crosses?" crosses":"");
            for(int a=0;a<v->nargs;a++)fprintf(stderr," %d",v->args[a]);fputc('\n',stderr);
        }
        fprintf(stderr,"    term %d cond=%d ret=%d succ",b->term,b->cond,b->ret);for(int s=0;s<b->nsucc;s++)fprintf(stderr," b%d",b->succ[s]);fputc('\n',stderr);
    }
    S=outer;
}
static void prepare_ssa(void){
    if(!optimize||debug_symbols||target_arm64||target_page||ssa_disabled)return;
    for(int i=0;i<all_functions.n;i++){Function *f=all_functions.v[i];f->ssa=ssa_build(f,false);if(f->ssa){S=f->ssa;f->ssa_size=ssa_count_live();S=NULL;}}
    for(int i=0;i<all_functions.n;i++){Function *f=all_functions.v[i];if(!f->ssa)continue;SsaFunction *g=ssa_build(f,true);if(g)f->ssa=g;}
    bool dump=getenv("ASSIS_SSA_DUMP")!=NULL;
    for(int i=0;i<all_functions.n;i++){
        Function *f=all_functions.v[i];if(!f->ssa)continue;S=f->ssa;ssa_allocate();
        if(ssa_frame_bytes()>=4096){f->ssa=NULL;S=NULL;continue;}
        S=NULL;if(dump)ssa_dump(f);
    }
}
