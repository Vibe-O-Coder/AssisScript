/* x86_64 selection for the complete typed IR. No Node or AST traversal. */
static int inline_self_slot=-1;
static void backend_emit_value(BackendValue *v);
static bool backend_constant_value(BackendValue *v,uint64_t *bits){
    if(v->kind==BV_CONSTANT){*bits=v->bits;return true;}
    if(v->kind==BV_SCALAR&&v->scalar->kind==IV_CONSTANT){*bits=v->scalar->value;return true;}return false;
}
static bool backend_plain_field_load(BackendValue *v);
static void backend_field_into(int reg,BackendValue *v);
static bool backend_operand_rcx(BackendValue *v){
    uint64_t bits;if(backend_constant_value(v,&bits)){immediate(RCX,bits);return true;}
    if(backend_plain_field_load(v)){backend_field_into(RCX,v);return true;}
    if(v->kind==BV_LOCAL){load_local(RCX,v->local);return true;}
    if(v->kind==BV_SCALAR)return ir_operand_rcx(v->scalar);return false;
}
/* A word field of `self` or of a non-inline local whose address needs no
 * null check: `mov reg,[base+off]`, no trap, no effect besides the read. */
static bool backend_plain_field_load(BackendValue *v){
    if(v->kind!=BV_LOAD||inline_type(v->type)||value_size(v->type)!=8||v->a->kind!=BV_ADDR_FIELD)return false;
    BackendValue *base=v->a->a;return base->kind==BV_SELF;
}
static void backend_field_into(int reg,BackendValue *v){
    if(inline_self_slot>=0){INS(0x48,0x8b);u8(&code,0x85+(unsigned)reg*8);u32(&code,(uint32_t)(-8*(inline_self_slot+1)));}
    else{INS(0x48,0x8b);u8(&code,0x45+(unsigned)reg*8);u8(&code,0xf8);}
    INS(0x48,0x8b);u8(&code,0x80+(unsigned)(reg*9));u32(&code,(uint32_t)v->a->offset);
}
static bool backend_rcx_able(BackendValue *v){
    uint64_t bits;if(backend_constant_value(v,&bits)||v->kind==BV_LOCAL||backend_plain_field_load(v))return true;
    if(v->kind!=BV_SCALAR)return false;IRExpr *e=v->scalar;if(e->kind==IV_CONSTANT||e->kind==IV_LOCAL)return true;
    int budget=24;return ir_fits_scratch(e,(int)(sizeof(ir_scratch)/sizeof(*ir_scratch)),&budget);
}
static bool backend_simple(BackendValue *v){
    uint64_t bits;return backend_constant_value(v,&bits)||v->kind==BV_LOCAL||(v->kind==BV_SCALAR&&v->scalar->kind==IV_LOCAL);
}
static bool backend_quiet(BackendValue *v){return !(v->effects&(IR_CALL|IR_WRITE|IR_ALLOC|IR_IO|IR_DROP));}
/* Leave a in RAX and b in RCX. When b needs RAX and a is a plain local or
 * constant, b may run first only if it cannot observe or change a. */
static void backend_emit_pair(BackendValue *a,BackendValue *b){
    if(!backend_rcx_able(b)&&backend_simple(a)&&backend_quiet(b)){backend_emit_value(b);movreg(RCX,RAX);backend_emit_value(a);return;}
    backend_emit_value(a);if(!backend_operand_rcx(b)){INS(0x50);backend_emit_value(b);movreg(RCX,RAX);INS(0x58);}
}
static bool backend_text_length(BackendValue *v){
    if(v->kind==BV_STRING){const char *zero=memchr(v->text,0,v->length);immediate(RAX,zero?(uint64_t)(zero-v->text):v->length);return true;}
    if(v->kind==BV_LOCAL&&v->local->length_slot>=0){Var length={0};length.ty=type_i64;length.slot=v->local->length_slot;length.reg=-1;load_local(RAX,&length);return true;}return false;
}
/* A base held in a non-inline local can be read after the index when the
 * index cannot call, write memory or allocate: no evaluation can observe or
 * change the base, so the order is unobservable. This removes push/pop. */
static bool backend_local_base(BackendValue *base,BackendValue *index){
    return base->kind==BV_LOCAL&&!inline_type(base->local->ty)&&!(index->effects&(IR_CALL|IR_WRITE|IR_ALLOC|IR_IO|IR_DROP));
}
static void backend_emit_index_operands(BackendValue *v){
    if(backend_local_base(v->a,v->b)){
        if(!backend_operand_rcx(v->b)){backend_emit_value(v->b);movreg(RCX,RAX);}
        load_local(RAX,v->a->local);return;
    }
    backend_emit_value(v->a);if(!backend_operand_rcx(v->b)){INS(0x50);backend_emit_value(v->b);movreg(RCX,RAX);INS(0x58);}
}
/* Memory operands of f64 trees: an address computation that makes no call
 * and evaluates no floating value leaves XMM registers untouched. */
static bool backend_xmm_free(BackendValue *v){
    if(!v||(v->effects&IR_CALL))return v==NULL;
    switch(v->kind){
    case BV_CONSTANT:case BV_LOCAL:case BV_SELF:case BV_ADDR_LOCAL:return true;
    case BV_SCALAR:return ir_xmm_free(v->scalar);
    case BV_ADDR_FIELD:case BV_ADDR_DEREF:return backend_xmm_free(v->a);
    case BV_ADDR_INDEX:return backend_xmm_free(v->a)&&backend_xmm_free(v->b);
    case BV_LOAD:return backend_xmm_free(v->a);
    default:return false;
    }
}
static bool backend_xmm_tree(BackendValue *v,int depth){
    if(depth>XMM_LIMIT||!ir_f64(v->type))return false;
    switch(v->kind){
    case BV_SCALAR:return ir_xmm_tree(v->scalar,depth)||(v->scalar->kind==IV_CALL?false:ir_xmm_free(v->scalar));
    case BV_CONSTANT:return true;
    case BV_LOCAL:return !inline_type(v->local->ty);
    case BV_LOAD:return backend_xmm_free(v->a);
    case BV_UNARY:return v->op=='-'&&depth<XMM_LIMIT&&backend_xmm_tree(v->a,depth);
    case BV_BINARY:return (v->op=='+'||v->op=='-'||v->op=='*'||v->op=='/')&&backend_xmm_tree(v->a,depth)&&backend_xmm_tree(v->b,depth+1);
    default:return false;
    }
}
static void backend_emit_xmm(BackendValue *v,int x){
    switch(v->kind){
    case BV_SCALAR:if(ir_xmm_tree(v->scalar,x)){ir_emit_xmm(v->scalar,x);return;}ir_emit_expr(v->scalar);xmm_from_rax(x);return;
    case BV_CONSTANT:xmm_constant(x,v->bits);return;
    case BV_LOCAL:xmm_load_local(x,v->local);return;
    case BV_LOAD:backend_emit_value(v->a);INS(0xf2,0x0f,0x10);u8(&code,(unsigned)(x*8));return;
    case BV_UNARY:backend_emit_xmm(v->a,x);xmm_constant(x+1,UINT64_C(0x8000000000000000));INS(0x66,0x0f,0x57);u8(&code,0xc0+(unsigned)(x*8+x+1));return;
    case BV_BINARY:backend_emit_xmm(v->a,x);backend_emit_xmm(v->b,x+1);INS(0xf2,0x0f);u8(&code,xmm_opcode(v->op));u8(&code,0xc0+(unsigned)(x*8+x+1));return;
    default:fatal("IR: árvore XMM inválida");
    }
}
static void backend_emit_index_address(BackendValue *v){
    if(!v->checked){backend_emit_index_operands(v);if(v->mode==BM_SLICE){INS(0x48,0x8b,0x00);}else if(v->mode==BM_COLLECTION){INS(0x48,0x8b,0x40,0x18);}}
    else{
        backend_emit_index_operands(v);nonnull(v->site);
        if(v->mode==BM_SLICE||v->mode==BM_COLLECTION){
            INS(0x48,0x3b,0x48,0x08);trap_if(0x83,9,v->site);
            if(v->mode==BM_SLICE){INS(0x48,0x8b,0x00);}else{INS(0x48,0x8b,0x40,0x18);}
        }else if(v->mode==BM_BUFFER){
            INS(0x48,0x8b,0x50,0xf0);int size=value_size(v->element);
            if(size>1&&!(size&(size-1))){unsigned shift=0;while((1u<<shift)!=(unsigned)size)shift++;INS(0x48,0xc1,0xea);u8(&code,shift);}
            else if(size>1){INS(0x50);movreg(RAX,RDX);INS(0x31,0xd2);immediate(RSI,(uint64_t)size);INS(0x48,0xf7,0xf6);movreg(RDX,RAX);INS(0x58);}
            INS(0x48,0x39,0xd1);trap_if(0x83,9,v->site);
        }
    }
    int size=value_size(v->element);
    if(size==1||size==2||size==4||size==8){INS(0x48,0x8d,0x04);u8(&code,0x08+(size==8?192:size==4?128:size==2?64:0));}
    else{if(size>1){INS(0x48,0x69,0xc9);u32(&code,(uint32_t)size);}INS(0x48,0x01,0xc8);}
}
/* Whole-program devirtualization: every class is known at emission. When
 * no class at or below the receiver's static class fills the slot with a
 * different method, the dynamic target is the static one. */
static bool backend_final_method(Function *callee,int slot){
    Class *owner=callee->owner;if(owner&&owner->value)return true; /* value struct methods never dispatch */
    if(!owner||slot<0)return false;
    for(int i=0;i<classes.n;i++){
        Class *c=classes.v[i];bool below=false;for(Class *base=c;base;base=base->base)if(base==owner){below=true;break;}
        if(below&&(slot>=c->methods.n||c->methods.v[slot]!=callee))return false;
    }
    return true;
}
/* Inline expansion of small direct (or devirtualized) calls. The callee's
 * locals are remapped into a reserved region of the caller frame for the
 * duration of the expansion and kept in memory there; its blocks are emitted
 * with fresh labels and `return` jumps to the end of the expansion. Only
 * callees without cleanups, tail calls, text length caches or inline-value
 * results qualify, so no hidden frame state is involved. One level only. */
static int inline_depth,inline_base;
static void backend_emit_blocks(BackendFunction *f);
static int backend_count_value(BackendValue *v,int budget){
    if(!v||budget<0)return budget;budget--;
    budget=backend_count_value(v->a,budget);budget=backend_count_value(v->b,budget);budget=backend_count_value(v->c,budget);
    for(int i=0;i<v->arguments.n&&budget>=0;i++)if(v->arguments.v[i]!=v->a)budget=backend_count_value(v->arguments.v[i],budget);
    return budget;
}
static bool backend_inline_body(BackendFunction *f){
    if(f->inline_state)return f->inline_state>0;
    Function *s=f->source;bool ok=!s->foreign&&!s->callback&&!inline_type(s->result)&&f->blocks.n<=12;int budget=64;
    for(int i=0;ok&&i<s->vars.n;i++){Var *v=s->vars.v[i];if(v->length_slot>=0)ok=false;}
    for(int i=0;ok&&i<f->blocks.n;i++){
        BackendBlock *b=f->blocks.v[i];if(b->terminator==BT_TAIL||b->return_saved)ok=false;
        if(b->condition)budget=backend_count_value(b->condition,budget);
        for(int j=0;ok&&j<b->instructions.n;j++){
            BackendInstruction *op=b->instructions.v[j];
            switch(op->kind){
            case BI_SITE:case BI_SCOPE_BEGIN:case BI_SCOPE_END:break;
            case BI_EVAL:case BI_STORE_LOCAL:budget=backend_count_value(op->value,budget);break;
            case BI_STORE_MEMORY:if(op->replace)ok=false;budget=backend_count_value(op->value,budget);budget=backend_count_value(op->address,budget);break;
            case BI_SAVE_RETURN:if(op->preserve)ok=false;budget=backend_count_value(op->value,budget);break;
            default:ok=false;
            }
        }
    }
    if(budget<0)ok=false;f->inline_state=ok?1:-1;return ok;
}
static bool backend_final_method(Function *callee,int slot);
static BackendFunction *backend_inline_target(BackendValue *v,Function *caller){
    if(!optimize||debug_symbols||target_arm64||v->kind!=BV_CALL||v->temp||!v->callee||v->callee==caller)return NULL;
    if(v->mode==BC_VIRTUAL){if(!backend_final_method(v->callee,v->offset))return NULL;}
    else if(v->mode!=BC_DIRECT&&v->mode!=BC_SUPER)return NULL;
    if(v->mode==BC_DIRECT&&v->callee->owner)return NULL;
    BackendFunction *f=backend_function(v->callee);return backend_inline_body(f)?f:NULL;
}
static int backend_inline_words_value(BackendValue *v,Function *caller,int words){
    if(!v)return words;
    BackendFunction *target=v->kind==BV_CALL?backend_inline_target(v,caller):NULL;
    if(target){int need=target->source->slots+(target->source->owner?1:0);if(need>words)words=need;}
    words=backend_inline_words_value(v->a,caller,words);words=backend_inline_words_value(v->b,caller,words);words=backend_inline_words_value(v->c,caller,words);
    for(int i=0;i<v->arguments.n;i++)words=backend_inline_words_value(v->arguments.v[i],caller,words);
    return words;
}
static int backend_inline_words(Function *caller){
    if(!optimize||debug_symbols||target_arm64||caller->foreign)return 0;
    BackendFunction *f=backend_function(caller);int words=0;
    for(int i=0;i<f->blocks.n;i++){
        BackendBlock *b=f->blocks.v[i];words=backend_inline_words_value(b->condition,caller,words);
        for(int j=0;j<b->arguments.n;j++)words=backend_inline_words_value(b->arguments.v[j],caller,words);
        for(int j=0;j<b->instructions.n;j++){BackendInstruction *op=b->instructions.v[j];words=backend_inline_words_value(op->value,caller,words);words=backend_inline_words_value(op->address,caller,words);for(int k=0;k<op->values.n;k++)words=backend_inline_words_value(op->values.v[k],caller,words);}
    }
    return words;
}
typedef struct {int slot,reg;} InlineSaved;
static void backend_emit_inline(BackendValue *v,BackendFunction *target){
    Function *callee=target->source;bool receiver=v->mode!=BC_DIRECT;int n=v->arguments.n;
    if(receiver){backend_emit_value(v->a);INS(0x50);}
    for(int i=0;i<n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}
    if(receiver){load_stack(RAX,n*8);nonnull(v->site);}
    InlineSaved *saved=mem((size_t)(callee->vars.n+1)*sizeof(*saved));
    for(int i=0;i<callee->vars.n;i++){Var *x=callee->vars.v[i];saved[i].slot=x->slot;saved[i].reg=x->reg;x->slot=inline_base+x->slot;x->reg=-1;}
    for(int i=n-1;i>=0;i--){INS(0x58);store_local(callee->params.v[i]);}
    if(receiver){INS(0x58);INS(0x48,0x89,0x85);u32(&code,(uint32_t)(-8*(inline_base+1)));}
    int outer_return=return_label,outer_self=inline_self_slot;
    return_label=new_label();inline_self_slot=receiver?inline_base:-1;inline_depth++;
    backend_emit_blocks(target);mark(return_label,&code);
    inline_depth--;return_label=outer_return;inline_self_slot=outer_self;
    for(int i=0;i<callee->vars.n;i++){Var *x=callee->vars.v[i];x->slot=saved[i].slot;x->reg=saved[i].reg;}
    free(saved);
}
static void backend_emit_call(BackendValue *v){
    if(!inline_depth){BackendFunction *target=backend_inline_target(v,generating);if(target){backend_emit_inline(v,target);return;}}
    if(v->mode==BC_CLOSURE){
        backend_emit_value(v->a);
        if(v->temp){INS(0x50);local_address(RAX,v->temp);INS(0x50);load_stack(RAX,8);}
        INS(0x50);for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}
        load_stack(RAX,v->arguments.n*8);nonnull(v->site);call_virtual(0);clean_stack(v->arguments.n+1+(v->temp?2:0));return;
    }
    if(v->mode==BC_INDIRECT){
        backend_emit_value(v->a);INS(0x50);if(v->temp){local_address(RAX,v->temp);INS(0x50);}
        for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}
        load_stack(RAX,(v->arguments.n+(v->temp?1:0))*8);nonnull(v->site);spill_move(true);INS(0xff,0xd0);spill_move(false);clean_stack(v->arguments.n+1+(v->temp?1:0));return;
    }
    if(v->temp){local_address(RAX,v->temp);INS(0x50);}
    if(v->mode==BC_VIRTUAL||v->mode==BC_SUPER){backend_emit_value(v->a);INS(0x50);}
    for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}
    if(v->mode==BC_VIRTUAL||v->mode==BC_SUPER){load_stack(RAX,v->arguments.n*8);nonnull(v->site);if(v->mode==BC_SUPER||backend_final_method(v->callee,v->offset))call_label(v->callee->label);else call_virtual(v->offset);}
    else call_label(v->callee->label);
    clean_stack(v->arguments.n+((v->mode==BC_VIRTUAL||v->mode==BC_SUPER)?1:0)+(v->temp?1:0));
}
static void backend_emit_try_construct(BackendValue *v){
    /* Reserve first, then evaluate every argument once, even on refusal.
     * Own arguments are consumed in both branches; failure drops in reverse. */
    immediate(RDI,(uint64_t)v->layout->size);site(RSI,v->site);rt_call(RT_try_alloc);INS(0x50);
    for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}
    load_stack(RAX,v->arguments.n*8);INS(0x48,0x85,0xc0);int failed=new_label(),done=new_label();branch_if(0x84,failed);
    if(v->tagged){INS(0x48,0xc7,0x00);u32(&code,(uint32_t)v->offset);}
    else{
        load_label(v->layout->label);load_stack(RDX,v->arguments.n*8);INS(0x48,0x89,0x02);
        for(int i=0;i<v->fields.n;i++){Field *f=v->fields.v[i];if(equal_type(f->ty,type_str)){load_label(string_label("",0));load_stack(RDX,v->arguments.n*8);INS(0x48,0x89,0x82);u32(&code,(uint32_t)f->offset);}}
    }
    if(v->tagged||v->layout->record){
        for(int i=0;i<v->arguments.n;i++){Field *f=v->fields.v[i];load_stack(RAX,(v->arguments.n-1-i)*8);load_stack(RDX,v->arguments.n*8);INS(0x48,0x81,0xc2);u32(&code,(uint32_t)f->offset);store_value(f->ty);}
    }else if(v->callee){load_stack(RAX,v->arguments.n*8);call_label(v->callee->label);}
    clean_stack(v->arguments.n);INS(0x58);branch(done);
    mark(failed,&code);
    for(int i=v->arguments.n-1;i>=0;i--){
        bool owned=(v->tagged||v->layout->record)?((Field*)v->fields.v[i])->owned:v->callee&&((Var*)v->callee->params.v[i])->ownership==1;
        if(owned){load_stack(RAX,(v->arguments.n-1-i)*8);gen_release(((BackendValue*)v->arguments.v[i])->type);}
    }
    clean_stack(v->arguments.n);INS(0x58);mark(done,&code);
}
static void backend_emit_construct(BackendValue *v){
    if(v->op==T_TRY_NEW){backend_emit_try_construct(v);return;}
    if(v->layout->value){
        int32_t base=-8*(v->temp->slot+1),size=v->layout->size;
        /* Small Copy values: direct qword stores instead of `rep stosb`,
         * whose startup cost dominates a 16-byte construction. */
        if(size<=128){for(int32_t k=0;k<size;k+=8){INS(0x48,0xc7,0x85);u32(&code,(uint32_t)(base+k));u32(&code,0);}}
        else{local_address(RDI,v->temp);immediate(RCX,(uint64_t)size);INS(0x31,0xc0,0xfc,0xf3,0xaa);}
        if(v->tagged){INS(0x48,0xc7,0x85);u32(&code,(uint32_t)base);u32(&code,(uint32_t)v->offset);}
        for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);Field *field=v->fields.v[i];INS(0x48,0x8d,0x95);u32(&code,(uint32_t)(base+field->offset));store_value(field->ty);}
        local_address(RAX,v->temp);return;
    }
    immediate(RDI,(uint64_t)v->layout->size);site(RSI,v->site);rt_call(RT_alloc);INS(0x50);
    if(v->tagged){
        INS(0x48,0xc7,0x00);u32(&code,(uint32_t)v->offset);
        for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);Field *field=v->fields.v[i];load_stack(RDX,0);INS(0x48,0x81,0xc2);u32(&code,(uint32_t)field->offset);store_value(field->ty);}INS(0x58);return;
    }
    load_label(v->layout->label);load_stack(RDX,0);INS(0x48,0x89,0x02);
    for(int i=0;i<v->fields.n;i++){Field *field=v->fields.v[i];if(equal_type(field->ty,type_str)){load_label(string_label("",0));load_stack(RDX,0);INS(0x48,0x89,0x82);u32(&code,(uint32_t)field->offset);}}
    for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}
    if(v->layout->record||v->layout->closure){for(int i=0;i<v->arguments.n;i++){Field *field=v->fields.v[i];load_stack(RAX,(v->arguments.n-1-i)*8);load_stack(RDX,v->arguments.n*8);INS(0x48,0x81,0xc2);u32(&code,(uint32_t)field->offset);store_value(field->ty);}clean_stack(v->arguments.n);}
    if(v->callee){load_stack(RAX,v->arguments.n*8);call_label(v->callee->label);clean_stack(v->arguments.n);}INS(0x58);
}
static void backend_emit_slice(BackendValue *v){
    backend_emit_value(v->a);nonnull(v->site);
    if(v->mode==BM_SLICE){INS(0x48,0x8b,0x48,0x08,0x48,0x8b,0x00);}
    else{INS(0x48,0x8b,0x48,0xf0);int size=value_size(v->element);if(size>1){INS(0x50);movreg(RAX,RCX);INS(0x31,0xd2);immediate(RSI,(uint64_t)size);INS(0x48,0xf7,0xf6);movreg(RCX,RAX);INS(0x58);}}
    INS(0x50,0x51);backend_emit_value(v->arguments.v[1]);INS(0x50);backend_emit_value(v->arguments.v[2]);movreg(RDX,RAX);INS(0x58,0x59,0x5e);
    int start=new_label(),count=new_label();INS(0x48,0x39,0xc8);branch_if(0x86,start);panic_at(9,v->site);mark(start,&code);
    INS(0x48,0x29,0xc1,0x48,0x39,0xca);branch_if(0x86,count);panic_at(9,v->site);mark(count,&code);
    int size=value_size(v->element);if(size>1){INS(0x48,0x69,0xc0);u32(&code,(uint32_t)size);}INS(0x48,0x01,0xc6);
    local_address(RAX,v->temp);INS(0x48,0x89,0x30,0x48,0x89,0x50,0x08);
}
static void backend_emit_runtime(BackendValue *v){
    switch(v->op){
    case T_NOW:rt_call(RT_now);return;
    case T_CIVIL:rt_call(RT_civil);return;
    case T_ARGC:rt_call(RT_argc);return;
    case T_IO_ERROR:rt_call(RT_io_error);return;
    case T_SLEEP:case T_FILE_REMOVE:case T_FILE_SYNC:case T_ARG_LEN:case T_FILE_CLOSE:
        backend_emit_value(v->a);movreg(RDI,RAX);rt_call(v->op==T_SLEEP?RT_sleep:v->op==T_FILE_REMOVE?RT_file_remove:v->op==T_FILE_SYNC?RT_file_sync:v->op==T_ARG_LEN?RT_arg_len:RT_file_close);return;
    case T_FILE_REPLACE:case T_FILE_OPEN:
        backend_emit_value(v->a);INS(0x50);backend_emit_value(v->arguments.v[1]);movreg(RSI,RAX);INS(0x5f);rt_call(v->op==T_FILE_OPEN?RT_file_open:RT_file_replace);return;
    case T_FILE_READ:case T_FILE_WRITE:case T_ARG_COPY:case T_WRITE_BYTES:
        for(int i=0;i<3;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);}INS(0x5a,0x5e,0x5f);
        if(v->mode==BM_SLICE){int valid=new_label();INS(0x48,0x3b,0x56,0x08);branch_if(0x86,valid);panic_at(4,v->site);mark(valid,&code);INS(0x48,0x8b,0x36);}
        else if(v->mode==BM_BUFFER){int valid=new_label();INS(0x48,0x3b,0x56,0xf0);branch_if(0x86,valid);panic_at(4,v->site);mark(valid,&code);}
        rt_call(v->op==T_FILE_READ?RT_file_read:v->op==T_FILE_WRITE?RT_file_write:v->op==T_WRITE_BYTES?RT_stdout_write:RT_arg_copy);return;
    case T_GROW:{
        backend_emit_value(v->a);INS(0x50);backend_emit_value(v->arguments.v[1]);
        int valid=new_label();immediate(RCX,(uint64_t)INT64_MAX/(unsigned)value_size(v->element));INS(0x48,0x39,0xc8);branch_if(0x86,valid);panic_at(4,v->site);mark(valid,&code);
        if(value_size(v->element)>1){INS(0x48,0x69,0xc0);u32(&code,(uint32_t)value_size(v->element));}
        movreg(RSI,RAX);INS(0x5f);site(RDX,v->site);rt_call(RT_realloc);return;
    }
    case T_READ:
        backend_emit_value(v->a);INS(0x50);backend_emit_value(v->arguments.v[1]);movreg(RSI,RAX);INS(0x5f);
        if(v->mode==BM_BUFFER){int valid=new_label();INS(0x48,0x3b,0x77,0xf0);branch_if(0x86,valid);panic_at(4,v->site);mark(valid,&code);}site(RDX,v->site);rt_call(RT_read);return;
    default:fatal("IR: intrínseco não resolvido (%d)",v->op);
    }
}
static void backend_emit_value(BackendValue *v){
    switch(v->kind){
    case BV_SCALAR:ir_emit_expr(v->scalar);return;
    case BV_CONSTANT:immediate(RAX,v->bits);break;
    case BV_STRING:load_label(string_label(v->text,v->length));break;
    case BV_LOCAL:load_local(RAX,v->local);break;
    case BV_SELF:if(inline_self_slot>=0){INS(0x48,0x8b,0x85);u32(&code,(uint32_t)(-8*(inline_self_slot+1)));}else{INS(0x48,0x8b,0x45,0xf8);}break;
    case BV_FUNCTION:load_label(v->mode?v->callee->callback_label:v->callee->label);break;
    case BV_ADDR_LOCAL:local_address(RAX,v->local);break;
    case BV_ADDR_FIELD:{
        BackendValue *base=v->a;
        /* A field of a Copy local is a fixed frame address. A snapshot of the
         * local made only to read this field is the local itself. */
        if(base->kind==BV_MATERIALIZE&&base->a->kind==BV_LOCAL)base=base->a;
        if(!v->nonnull&&base->kind==BV_LOCAL&&inline_type(base->local->ty)&&value_type(base->local->ty)){INS(0x48,0x8d,0x85);u32(&code,(uint32_t)(-8*(base->local->slot+1)+v->offset));break;}
        /* `self` is never null: every call site checks its receiver. */
        backend_emit_value(v->a);if(v->nonnull&&v->a->kind!=BV_SELF)nonnull(v->site);if(v->offset){INS(0x48,0x05);u32(&code,(uint32_t)v->offset);}break;
    }
    case BV_ADDR_INDEX:backend_emit_index_address(v);break;
    case BV_ADDR_DEREF:backend_emit_value(v->a);nonnull(v->site);break;
    case BV_LOAD:
        if(backend_plain_field_load(v)){backend_field_into(RAX,v);break;}
        if(v->a->kind==BV_ADDR_FIELD&&!inline_type(v->type)&&value_size(v->type)==8&&v->a->offset){
            BackendValue *f=v->a;backend_emit_value(f->a);if(f->nonnull&&f->a->kind!=BV_SELF)nonnull(f->site);INS(0x48,0x8b,0x80);u32(&code,(uint32_t)f->offset);break;
        }
        backend_emit_value(v->a);load_value(v->type);break;
    case BV_TAKE:backend_emit_value(v->a);movreg(RDX,RAX);load_value(v->type);INS(0x48,0xc7,0x02);u32(&code,0);break;
    case BV_UNARY:
        backend_emit_value(v->a);if(v->op=='-'){if(floating(v->a->type)){immediate(RCX,v->a->type.kind==TY_F32?UINT64_C(0x80000000):UINT64_C(0x8000000000000000));INS(0x48,0x31,0xc8);}else{INS(0x48,0xf7,0xd8);}}
        else if(v->op=='~'){INS(0x48,0xf7,0xd0);}else if(v->op=='!'){INS(0x48,0x85,0xc0);bool_result(0x94);}break;
    case BV_BINARY:{
        if(backend_xmm_tree(v,0)){backend_emit_xmm(v,0);rax_from_xmm(0);break;}
        if(v->op==T_AND||v->op==T_OR){backend_emit_value(v->a);int done=new_label();INS(0x48,0x85,0xc0);branch_if(v->op==T_AND?0x84:0x85,done);backend_emit_value(v->b);mark(done,&code);}
        else{uint64_t bits;if((equal_type(v->a->type,type_i64)||equal_type(v->a->type,type_u8))&&backend_constant_value(v->b,&bits)){backend_emit_value(v->a);if(immediate_operation(v->op,bits))break;immediate(RCX,bits);}
            else backend_emit_pair(v->a,v->b);gen_operation(v->op,v->a->type,v->b->type,v->site);}break;
    }
    case BV_CAST:
        backend_emit_value(v->a);if(v->op==T_BOOL){if(floating(v->a->type)){immediate(RDX,v->a->type.kind==TY_F32?UINT64_C(0x7fffffff):UINT64_C(0x7fffffffffffffff));INS(0x48,0x21,0xd0);}INS(0x48,0x85,0xc0);bool_result(0x95);}else gen_numeric_cast(v->a->type,v->type);break;
    case BV_CALL:backend_emit_call(v);break;
    case BV_CONSTRUCT:backend_emit_construct(v);break;
    case BV_ARRAY:backend_emit_value(v->a);INS(0x50);for(int i=0;i<v->arguments.n;i++){backend_emit_value(v->arguments.v[i]);INS(0x50);call_label(v->callee->label);clean_stack(1);}INS(0x58);break;
    case BV_TYPE_TEST:case BV_DOWNCAST:{
        backend_emit_value(v->a);INS(0x50,0x48,0x85,0xc0);int yes=new_label(),no=new_label(),done=new_label();branch_if(0x84,no);INS(0x48,0x8b,0x08);
        for(int i=0;i<v->matches.n;i++){Class *match=v->matches.v[i];load_label(match->label);INS(0x48,0x39,0xc1);branch_if(0x84,yes);}
        mark(no,&code);clean_stack(1);INS(0x31,0xc0);branch(done);mark(yes,&code);INS(0x58);if(v->kind==BV_TYPE_TEST)immediate(RAX,1);mark(done,&code);break;
    }
    case BV_STRING_INDEX:
        if((v->a->kind==BV_LOCAL&&v->a->local->length_slot>=0)||v->a->kind==BV_STRING){
            backend_emit_value(v->a);INS(0x50);backend_emit_value(v->b);INS(0x50);backend_text_length(v->a);INS(0x59,0x5a);int valid=new_label();INS(0x48,0x39,0xc1);branch_if(0x82,valid);panic_at(6,v->site);mark(valid,&code);INS(0x0f,0xb6,0x04,0x0a);
        }else{backend_emit_value(v->a);INS(0x50);backend_emit_value(v->b);movreg(RSI,RAX);INS(0x5f);site(RDX,v->site);rt_call(RT_strbyte);}break;
    case BV_UTF8:load_label(string_label(v->text,v->length));local_address(RDX,v->temp);INS(0x48,0x89,0x02);immediate(RAX,v->length);INS(0x48,0x89,0x42,0x08);movreg(RAX,RDX);break;
    case BV_SLICE:backend_emit_slice(v);break;
    case BV_ALLOC:
        backend_emit_value(v->a);if(v->op==T_BUFFER||v->op==T_TRY_BUFFER){
            int valid=new_label(),sized=new_label();immediate(RCX,(uint64_t)INT64_MAX/(unsigned)value_size(v->element));INS(0x48,0x39,0xc8);branch_if(0x86,valid);
            if(v->op==T_TRY_BUFFER){immediate(RAX,UINT64_MAX);branch(sized);}else panic_at(4,v->site);
            mark(valid,&code);if(value_size(v->element)>1){INS(0x48,0x69,0xc0);u32(&code,(uint32_t)value_size(v->element));}mark(sized,&code);
        }movreg(RDI,RAX);site(RSI,v->site);rt_call(v->op==T_TRY_BUFFER?RT_try_alloc:RT_alloc);break;
    case BV_LENGTH:
        backend_emit_value(v->a);
        if(slice_type(v->a->type)){INS(0x48,0x8b,0x40,0x08);}
        else if(v->a->type.depth){nonnull(v->site);INS(0x48,0x8b,0x40,0xf0);int size=value_size(pointed(v->a->type));if(size>1){INS(0x31,0xd2);immediate(RCX,(uint64_t)size);INS(0x48,0xf7,0xf1);}}
        else if(collection_of(v->a->type)){nonnull(v->site);INS(0x48,0x8b,0x40,0x08);}else if(!backend_text_length(v->a)){movreg(RDI,RAX);rt_call(RT_len);}break;
    case BV_ASSERT:{
        backend_emit_value(v->a);int valid=new_label();INS(0x48,0x85,0xc0);branch_if(0x85,valid);
        if(v->arguments.n==2){backend_emit_value(v->arguments.v[1]);movreg(RDI,RAX);immediate(RSI,2);rt_call(RT_print_str);immediate(RDI,10);immediate(RSI,2);rt_call(RT_print_char);}panic_at(10,v->site);mark(valid,&code);break;
    }
    case BV_NONNULL:backend_emit_value(v->a);nonnull(v->site);break;
    case BV_REINTERPRET:backend_emit_value(v->a);break;
    case BV_RUNTIME:backend_emit_runtime(v);break;
    case BV_MATERIALIZE:backend_emit_value(v->a);local_address(RDX,v->local);store_value(v->type);break;
    case BV_COND:{backend_emit_value(v->a);int no=new_label(),done=new_label();INS(0x48,0x85,0xc0);branch_if(0x84,no);backend_emit_value(v->b);branch(done);mark(no,&code);backend_emit_value(v->c);mark(done,&code);break;}
    default:fatal("IR: opcode de valor inválido (%d)",v->kind);
    }
    if(!v->type.depth&&v->type.kind>=TY_I8)normalize_numeric(v->type);
}
static void backend_emit_false(BackendValue *v,int label){
    if(v->kind==BV_SCALAR){ir_emit_branch(v->scalar,label,false);return;}
    if(v->kind==BV_BINARY&&(v->op=='<'||v->op=='>'||v->op==T_LE||v->op==T_GE)&&backend_xmm_tree(v->a,0)&&backend_xmm_tree(v->b,1)){
        backend_emit_xmm(v->a,0);backend_emit_xmm(v->b,1);branch_if(xmm_compare(v->op)^1,label);return;
    }
    if(v->kind==BV_BINARY&&(v->op==T_EQ||v->op==T_NE||v->op=='<'||v->op=='>'||v->op==T_LE||v->op==T_GE)&&!equal_type(v->a->type,type_str)&&!value_type(v->a->type)&&!floating(v->a->type)&&(!integer(v->a->type)||equal_type(v->a->type,type_i64)||equal_type(v->a->type,type_u8))){
        unsigned cc=v->op==T_EQ?0x85:v->op==T_NE?0x84:v->op=='<'?0x8d:v->op==T_LE?0x8f:v->op=='>'?0x8e:0x8c;uint64_t bits;
        if(backend_constant_value(v->b,&bits)&&(int64_t)bits>=INT32_MIN&&(int64_t)bits<=INT32_MAX){backend_emit_value(v->a);INS(0x48,0x3d);u32(&code,(uint32_t)bits);}
        else{backend_emit_pair(v->a,v->b);INS(0x48,0x39,0xc8);}branch_if(cc,label);return;
    }
    backend_emit_value(v);INS(0x48,0x85,0xc0);branch_if(0x84,label);
}
/* `x = x op k` and `x = k` on an i64 local update the register or the
 * frame slot directly, without staging the value through RAX. */
static bool backend_store_in_place(BackendInstruction *op){
    Var *local=op->local;if(!equal_type(local->ty,type_i64))return false;bool reg=local->reg>=0;
    if(op->value->kind==BV_BINARY){
        BackendValue *b=op->value;uint64_t k;
        if(b->a->kind!=BV_LOCAL||b->a->local!=local||!equal_type(b->type,type_i64))return false;
        if(!backend_constant_value(b->b,&k)){
            if(!reg||!ir_alu_opcode(b->op)||!backend_rcx_able(b->b))return false;
            backend_operand_rcx(b->b);u8(&code,local->reg>=8?0x49:0x48);u8(&code,ir_alu_opcode(b->op));u8(&code,0xc8+(unsigned)(local->reg&7));return true;
        }
        IRExpr lhs={0},rhs={0},bin={0};lhs.kind=IV_LOCAL;lhs.local=local;lhs.type=type_i64;rhs.kind=IV_CONSTANT;rhs.value=k;rhs.type=type_i64;
        bin.kind=IV_BINARY;bin.op=b->op;bin.a=&lhs;bin.b=&rhs;bin.type=type_i64;
        BackendValue scalar={0};scalar.kind=BV_SCALAR;scalar.scalar=&bin;BackendInstruction copy=*op;copy.value=&scalar;return backend_store_in_place(&copy);
    }
    if(op->value->kind!=BV_SCALAR)return false;
    IRExpr *v=op->value->scalar;
    if(reg&&v->kind==IV_BINARY&&v->a->kind==IV_LOCAL&&v->a->local==local&&v->b->kind!=IV_CONSTANT&&equal_type(v->type,type_i64)&&ir_alu_opcode(v->op)&&ir_rcx_able(v->b)){
        ir_operand_rcx(v->b);u8(&code,local->reg>=8?0x49:0x48);u8(&code,ir_alu_opcode(v->op));u8(&code,0xc8+(unsigned)(local->reg&7));return true;
    }
    if(v->kind==IV_CONSTANT){
        if(reg){if(!v->value){if(local->reg>=8)u8(&code,0x45);INS(0x31);u8(&code,0xc0+(unsigned)((local->reg&7)*9));}else if(v->value<=UINT32_MAX){if(local->reg>=8)u8(&code,0x41);u8(&code,0xb8+(unsigned)(local->reg&7));u32(&code,(uint32_t)v->value);}else return false;return true;}
        if((int64_t)v->value<INT32_MIN||(int64_t)v->value>INT32_MAX)return false;
        INS(0x48,0xc7,0x85);u32(&code,(uint32_t)(-8*(local->slot+1)));u32(&code,(uint32_t)v->value);return true;
    }
    if(v->kind!=IV_BINARY||v->a->kind!=IV_LOCAL||v->a->local!=local||v->b->kind!=IV_CONSTANT||!equal_type(v->type,type_i64))return false;
    unsigned opcode=v->op=='+'?0:v->op=='-'?5:v->op=='&'?4:v->op=='|'?1:v->op=='^'?6:8;
    if(opcode==8||(int64_t)v->b->value<INT32_MIN||(int64_t)v->b->value>INT32_MAX)return false;
    if(reg){u8(&code,local->reg>=8?0x49:0x48);INS(0x81);u8(&code,0xc0+opcode*8+(unsigned)(local->reg&7));}
    else{INS(0x48,0x81);u8(&code,0x85+opcode*8);u32(&code,(uint32_t)(-8*(local->slot+1)));}
    u32(&code,(uint32_t)v->b->value);return true;
}
static void backend_emit_instruction(BackendInstruction *op){
    switch(op->kind){
    case BI_SITE:if(debug_symbols){DebugSite *site=mem(sizeof(*site));site->offset=code.n;site->token=op->site;push(&debug_sites,site);}break;
    case BI_SCOPE_BEGIN:op->scope->code_start=code.n;break;
    case BI_SCOPE_END:op->scope->code_end=code.n;break;
    case BI_EVAL:backend_emit_value(op->value);break;
    case BI_STORE_LOCAL:if(backend_store_in_place(op))break;backend_emit_value(op->value);cache_text_length(op->local);store_local(op->local);break;
    case BI_STORE_MEMORY:
        backend_emit_value(op->address);INS(0x50);
        if(op->replace){backend_emit_value(op->value);INS(0x50);load_stack(RAX,8);load_value(op->type);gen_release(op->type);INS(0x58,0x5a);store_value(op->type);break;}
        if(op->op=='=')backend_emit_value(op->value);
        else{load_value(op->type);INS(0x50);backend_emit_value(op->value);movreg(RCX,RAX);INS(0x58);gen_operation(op->op,op->type,op->value->type,op->site);}INS(0x5a);store_value(op->type);break;
    case BI_DROP_LOCAL:load_local(RAX,op->local);gen_release(op->type);break;
    case BI_DROP_VALUE:backend_emit_value(op->value);gen_release(op->type);break;
    case BI_FREE_SLOT:backend_emit_value(op->address);INS(0x50);load_value(op->type);gen_release(op->type);INS(0x5a,0x48,0xc7,0x02);u32(&code,0);break;
    case BI_SAVE_RETURN:
        if(op->value)backend_emit_value(op->value);else{INS(0x31,0xc0);}
        if(inline_type(op->type)){INS(0x48,0x8b,0x95);u32(&code,(uint32_t)(16+8*(generating->params.n+(generating->owner?1:0))));store_value(op->type);}if(op->preserve){INS(0x50);}break;
    case BI_PRINT:
        for(int i=0;i<op->values.n;i++){backend_emit_value(op->values.v[i]);INS(0x50);}
        for(int i=0;i<op->values.n;i++){
            if(i&&op->op!=T_WRITE){immediate(RDI,32);immediate(RSI,1);rt_call(RT_print_char);}
            BackendValue *value=op->values.v[i];Type type=value->type;load_stack(RDI,(op->values.n-1-i)*8);if(type.kind==TY_F32&&!type.depth){movreg(RAX,RDI);gen_numeric_cast(type,(Type){TY_F64,0,NULL,NULL});movreg(RDI,RAX);}immediate(RSI,1);
            if(slice_type(type)){INS(0x48,0x8b,0x57,0x08,0x48,0x8b,0x37);immediate(RDI,1);rt_call(RT_write);}else rt_call(floating(type)?RT_print_float:unsigned_integer(type)&&type.kind!=TY_U8?RT_print_uint:numeric(type)?RT_print_int:equal_type(type,type_bool)?RT_print_bool:equal_type(type,type_str)?RT_print_str:RT_print_ptr);
        }
        clean_stack(op->values.n);if(op->op!=T_WRITE){immediate(RDI,10);immediate(RSI,1);rt_call(RT_print_char);}break;
    default:fatal("IR: opcode d'instrução inválido");
    }
}
static bool backend_rotatable(BackendBlock *test,BackendBlock *from){
    if(debug_symbols||test==from||test->terminator!=BT_BRANCH||test->condition->kind!=BV_SCALAR||test->condition->scalar->effects&(IR_CALL|IR_WRITE|IR_ALLOC|IR_IO|IR_DROP))return false;
    for(int i=0;i<test->instructions.n;i++)if(((BackendInstruction*)test->instructions.v[i])->kind!=BI_SITE)return false;
    return test->yes<=from->id;
}
static void backend_emit_function(BackendFunction *f){backend_emit_blocks(f);}
static void backend_emit_blocks(BackendFunction *f){
    for(int i=0;i<f->blocks.n;i++)((BackendBlock*)f->blocks.v[i])->label=new_label();
    for(int i=0;i<f->layout.n;i++){
        BackendBlock *b=f->layout.v[i];mark(b->label,&code);for(int j=0;j<b->instructions.n;j++)backend_emit_instruction(b->instructions.v[j]);
        BackendBlock *next=i+1<f->layout.n?f->layout.v[i+1]:NULL;
        switch(b->terminator){
        case BT_JUMP:{
            BackendBlock *target=f->blocks.v[b->yes];
            if(target!=next&&backend_rotatable(target,b)){
                /* Loop rotation: repeat a bare scalar test at the back edge so
                 * each iteration takes one conditional branch, not two. */
                BackendBlock *yes=f->blocks.v[target->yes],*no=f->blocks.v[target->no];
                ir_emit_branch(target->condition->scalar,yes->label,true);if(no!=next)branch(no->label);break;
            }
            if(target!=next)branch(target->label);break;
        }
        case BT_BRANCH:backend_emit_false(b->condition,((BackendBlock*)f->blocks.v[b->no])->label);if(f->blocks.v[b->yes]!=next)branch(((BackendBlock*)f->blocks.v[b->yes])->label);break;
        case BT_MATCH:backend_emit_value(b->condition);for(int j=0;j<b->cases.n;j++){BackendCase *choice=b->cases.v[j];INS(0x48,0x81,0x38);u32(&code,(uint32_t)choice->tag);branch_if(0x84,((BackendBlock*)f->blocks.v[choice->target])->label);}panic_at(10,b->site);break;
        case BT_RETURN:if(b->return_saved){INS(0x58);}if(next)branch(return_label);break;
        case BT_TAIL:for(int j=0;j<b->arguments.n;j++){backend_emit_value(b->arguments.v[j]);INS(0x50);}for(int j=b->arguments.n-1;j>=0;j--){INS(0x58);store_local(f->source->params.v[j]);}branch(generating_body);break;
        case BT_TRAP:case BT_UNREACHABLE:panic_at(7,b->site);break;
        default:fatal("IR: terminador inválido");
        }
    }
}
