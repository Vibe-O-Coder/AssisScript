/* ASV2 scalar profile. Validation inspects the entire checked source (including
 * dead branches); emission uses typed IR after destruction of the checked AST.
 * No native runtime, pointers, file authority or C import is embedded. */
/* AssisWeb (format ASV3) adds three value shapes that still fit one register:
 * a value struct with one int/bool field ("newtype", e.g. Node), an enum whose
 * variants carry no fields (the tag, e.g. EventKind) and a borrowed byte slice
 * that names a read-only page text as (offset<<32)|length. */
static bool page_web;
static Buffer page_data;
static Class *page_class(Type t){return !t.depth&&t.kind==TY_OBJ?find_class(t.name):NULL;}
static bool page_scalar_class(Class *c){
    if(!c||!c->value||c->type_params.n||(c->generic&&!page_web))return false;
    if(c->tagged){for(int i=0;i<c->variants.n;i++)if(((Variant*)c->variants.v[i])->fields.n)return false;return true;}
    if(c->fields.n!=1||c->methods.n!=c->own_methods.n)return false;
    Field *f=c->fields.v[0];return !f->ty.depth&&(f->ty.kind==TY_I64||f->ty.kind==TY_BOOL);
}
static bool page_text_type(Type t){return slice_type(t)&&equal_type(slice_element(t),type_u8);}
static bool page_one_type(Type t){return !t.depth&&(t.kind==TY_I64||t.kind==TY_BOOL||page_scalar_class(page_class(t)));}
/* ASV3 pairs: an enum whose variants carry at most one one-register field
 * (Option<Node>, Result<int, WebError>) lives in two registers: tag, payload. */
static bool page_pair_class(Class *c){
    if(!page_web||!c||!c->value||!c->tagged||c->type_params.n)return false;
    bool payload=false;
    for(int i=0;i<c->variants.n;i++){Variant *v=c->variants.v[i];if(v->fields.n>1)return false;
        if(v->fields.n){Field *f=v->fields.v[0];if(!page_one_type(f->ty)||f->owned)return false;payload=true;}}
    return payload;
}
static bool page_pair_type(Type t){return !t.depth&&page_pair_class(page_class(t));}
static int page_width(Type t){return page_pair_type(t)?2:1;}
/* Phase 4: a handler value fn(Event): void is one register holding its export index. */
static bool page_handler_type(Type t){
    if(!page_web||t.depth||t.kind!=TY_FN||!t.ref||t.ref->closure||t.ref->arguments.n!=1||!isvoid(*t.ref->result))return false;
    Class *c=page_class(*(Type*)t.ref->arguments.v[0]);return c&&same(c->t->text,"Event");
}
static bool page_type(Type t){return page_one_type(t)||page_pair_type(t)||page_handler_type(t);}
static bool page_exported(Function *f){
    if(!page_web||f->owner||f==main_function||f->foreign||f->params.n!=1||!isvoid(f->result))return false;
    Class *c=page_class(((Var*)f->params.v[0])->ty);return c&&same(c->t->text,"Event");
}
/* These names describe VM imports, never a native dynamic-library allowance. */
static const char *page_web_imports[]={"document_find_by_id","node_set_text","node_set_number","node_set_hidden","node_set_disabled",
    "node_is_hidden","node_is_disabled","node_is_checked","node_focus","node_kind","event_kind","event_target","event_prevent_default",
    "state_get","state_set","state_remove","console_write","console_write_number","document_query_by_id","text_new","text_append","text_append_number","text_append_text","text_length","text_clear","node_set_text_from","text_equals","node_set_click","node_clear_click","net_get","net_post","net_on_done","net_cancel","event_request","event_status","event_body_to","storage_set_text","storage_get_text","storage_set_int","storage_get_int","storage_remove","node_add_class","node_remove_class","node_toggle_class","node_has_class","node_state_get","node_state_select","node_state_write","node_state_remove","document_query_all","list_length","list_at","timer_after","timer_every","timer_cancel","node_append","node_remove","node_set_rest","node_clear_rest"};
/* Parameter shapes: i int/handle, b bool, t borrowed text, h handler (export index). */
static const char *page_web_shapes[]={"t","it","ii","ib","ib","i","i","i","i","i","i","i","i","t","ti","t","it","ii","t","","it","ii","ii","i","i","ii","it","ih","i","t","ti","ih","i","i","i","ii","ti","ti","ti","t","t","it","it","it","it","it","it","ii","it","t","i","ii","ih","ih","i","it","i","ih","i"};
#define PAGE_WEB_FIRST 32
static int page_web_count(void){return (int)(sizeof(page_web_imports)/sizeof(page_web_imports[0]));}
static int page_import(Function *f){
    if(!f||!f->foreign||f->result_mode)return 0;
    if(same(f->foreign_library[0],"assis_web_v1")&&same(f->foreign_library[1],"assis_web_v1")){
        Class *result=page_class(f->result);if(!equal_type(f->result,type_i64)&&!(result&&result->tagged&&page_scalar_class(result)))return 0;
        for(int i=0;i<page_web_count();i++)if(same(f->foreign_symbol,page_web_imports[i])){
            const char *shape=page_web_shapes[i];if(f->params.n!=(int)strlen(shape))return 0;
            for(int j=0;j<f->params.n;j++){Var *p=f->params.v[j];
                if(shape[j]=='t'){if(p->ownership!=2||!page_text_type(p->ty))return 0;}
                else if(shape[j]=='h'){page_web=true;if(p->ownership||!page_handler_type(p->ty))return 0;}
                else if(p->ownership||!equal_type(p->ty,shape[j]=='b'?type_bool:type_i64))return 0;}
            page_web=true;return PAGE_WEB_FIRST+i;
        }
        return 0;
    }
    if(!equal_type(f->result,type_i64)||!same(f->foreign_library[0],"assis_htdl_v1")||!same(f->foreign_library[1],"assis_htdl_v1"))return 0;
    const char *names[]={"counter_add_v1","event_get_v1","state_get_v1","state_set_v1","node_at_v1","node_kind_v1","node_flags_v1","node_count_v1"};
    for(int i=0;i<8;i++)if(same(f->foreign_symbol,names[i])){
        if(f->params.n!=(i==3?2:1))return 0;
        for(int j=0;j<f->params.n;j++){Var *p=f->params.v[j];if(p->ownership||!equal_type(p->ty,type_i64))return 0;}
        return i+1;
    }
    return 0;
}
static int page_import_arity(int id){return id>=PAGE_WEB_FIRST?(int)strlen(page_web_shapes[id-PAGE_WEB_FIRST]):id==4?2:1;}
static void page_require_type(Type t,Token *site){if(!page_type(t))error(site,"page-asv2: tipo fora do perfil int/bool");}
/* Compiler temporaries (n->temp) only hold copies of one-register values; the
 * page backend reuses the value register and gives them no local slot. */
static Vec page_temps;
static bool page_is_temp(Var *v){
    if(v->t&&v->t->kind==T_STR&&page_text_type(v->ty))return true; /* literal text temporaries: the literal is inlined */
    for(int i=0;i<page_temps.n;i++)if(page_temps.v[i]==v)return true;return false;
}
static int page_local_count(Function *f){int n=0;for(int i=0;i<f->vars.n;i++){Var *v=f->vars.v[i];if(!page_is_temp(v))n+=page_width(v->ty);}return n;}
static int page_param_registers(Function *f){int n=f->owner&&f->receiver_mode?1:0;for(int i=0;i<f->params.n;i++)n+=page_width(((Var*)f->params.v[i])->ty);return n;}
static void page_require_text(Node *n){
    /* Text is a literal or a local/parameter holding one; there is no text arithmetic yet. */
    if(n->kind==N_STR)return;
    if(n->kind==N_NAME&&page_text_type(n->ty))return;
    if(n->kind==N_BUILTIN&&n->op==T_UTF8&&n->items.n==1&&((Node*)n->items.v[0])->kind==N_STR)return;
    error(n->t,"page-asv2: texto só como literal ou local de texto");
}
static void page_check_node(Node *n){
    if(!n)return;if(n->temp&&!page_is_temp(n->temp))push(&page_temps,n->temp);
    switch(n->kind){
    case N_CALL:
        if(!n->fn||(n->fn->foreign&&!page_import(n->fn))||(n->fn->owner&&!page_scalar_class(n->fn->owner)))error(n->t,"page-asv2: somente chamada direta, método de value struct ou import do SDK");
        for(int i=0;i<n->items.n;i++){Node *arg=n->items.v[i];if(page_text_type(arg->ty))page_require_text(arg);else page_check_node(arg);}
        if(n->fn->owner)page_check_node(n->a->a);
        if(!isvoid(n->ty))page_require_type(n->ty,n->t);
        return;
    case N_INT:case N_BOOL:case N_NAME:case N_UNARY:case N_BINARY:case N_COND:case N_SELF:
        if(n->kind==N_NAME&&page_text_type(n->ty))break; /* a text local is one packed register */
        if(n->kind==N_NAME&&n->fn&&!n->var){if(!page_exported(n->fn))error(n->t,"page-asv2: só handlers fn(event: Event) viram valores");break;}
        page_require_type(n->ty,n->t);break;
    case N_NEW:if(!page_scalar_class(n->cls)&&!page_pair_class(n->cls))error(n->t,"page-asv2: new só de value struct com um campo int/bool ou enum sem dados");
        page_require_type(n->ty,n->t);break;
    case N_MEMBER:if(!page_scalar_class(page_class(n->a->ty)))error(n->t,"page-asv2: campo fora do perfil");page_require_type(n->ty,n->t);break;
    case N_MATCH:if(!(page_scalar_class(n->cls)&&n->cls->tagged)&&!page_pair_class(n->cls))error(n->t,"page-asv2: match só em enum sem dados");break;
    case N_ARM:break;
    case N_BUILTIN:
        if(n->op==T_UTF8){page_require_text(n);return;}
        if(n->op!=T_I64&&n->op!=T_BOOL&&n->op!=T_NUMTYPE)error(n->t,"page-asv2: builtin fora do perfil");page_require_type(n->ty,n->t);break;
    case N_LET:page_require_type(n->decl,n->t);break;
    case N_ASSIGN:if(n->a->kind!=N_NAME)error(n->t,"page-asv2: somente locais escalares");break;
    case N_BLOCK:case N_IF:case N_WHILE:case N_RETURN:case N_BREAK:case N_CONTINUE:case N_EXPR:case N_UNSAFE:break;
    default:error(n->t,"page-asv2: recurso fora do perfil (sem FFI/IO/objetos/ponteiros)");
    }
    page_check_node(n->a);page_check_node(n->b);page_check_node(n->c);page_check_node(n->step);
    for(int i=0;i<n->items.n;i++)page_check_node(n->items.v[i]);
}
static bool page_receiver(Function *f){return f->owner&&f->receiver_mode;}
static void page_check_profile(void){
    for(int i=0;i<all_functions.n;i++)if(((Function*)all_functions.v[i])->foreign)page_import(all_functions.v[i]);
    /* Generic enums are allowed for AssisWeb: each instance (Option<Node>) is checked as its own class. */
    if(source_bytes>65536||tokens.n>16384||source_files.n+source_aliases.n>16||all_functions.n>(page_web?256:128)||generic_functions.n||(generic_classes.n&&!page_web))
        fatal("page-asv2: limite do perfil (64 KiB/16384 tokens/16 módulos/128 funções, 256 com std/web; sem generics)");
    for(int i=0;i<classes.n;i++){Class *c=classes.v[i];if(c->type_params.n&&page_web)continue;if(!page_scalar_class(c)&&!page_pair_class(c))error(c->t,page_web?"page-asv2: só value struct com um campo int/bool, enum sem dados ou enum com um campo int/bool/Node por variante":"page-asv2: só value struct com um campo int/bool ou enum sem dados");}
    /* ASV3 frames have 32 registers; AssisWeb pages may use 24 of them for locals. */
    int max_locals=page_web?24:8;
    for(int i=0;i<global_constants.n;i++){GlobalConstant *g=global_constants.v[i];page_require_type(g->ty,g->t);page_check_node(g->value);}
    for(int i=0;i<all_functions.n;i++){
        Function *f=all_functions.v[i];
        if(f->foreign){if(!page_import(f))error(f->t,"page-asv2: extern fora do SDK do perfil");continue;}
        if((f->owner&&(!page_scalar_class(f->owner)||!page_receiver(f)))||f->callback||page_param_registers(f)>(page_web?8:4)||f->result_mode||(!page_type(f->result)&&!isvoid(f->result))||(f==main_function&&page_pair_type(f->result)))
            error(f->t,page_web?"page-asv2: assinatura fora do perfil (até 8 registradores de argumento; Option/Result ocupam 2)":"page-asv2: assinatura fora do perfil (0..4 argumentos int/bool/value struct/texto)");
        page_check_node(f->body);
        if(page_local_count(f)+page_receiver(f)>max_locals)error(f->t,page_web?"page-asv2: limite de 24 locais incluindo argumento":"page-asv2: limite de oito locais incluindo argumento");
        for(int j=0;j<f->vars.n;j++){Var *v=f->vars.v[j];
            if(page_text_type(v->ty)){if(v->ownership==1)error(v->t,"page-asv2: texto só emprestado");continue;}
            page_require_type(v->ty,v->t);if(v->ownership)error(v->t,"page-asv2: local deve ser escalar por valor");}
    }
}
typedef struct {int op,a,b,c;int32_t immediate;Function *callee;int block;} PageInstruction;
typedef struct {BackendFunction *ir;int start,*blocks;} PageFunction;
static Vec page_code,page_functions;
static PageFunction *page_function(Function *source){for(int i=0;i<page_functions.n;i++){PageFunction *f=page_functions.v[i];if(f->ir->source==source)return f;}fatal("page-asv2: função não resolvida");return NULL;}
static PageInstruction *page_op(int op,int a,int b,int c,int32_t immediate){
    if(page_code.n==16384)fatal("page-asv2: limite de 16384 instruções");
    PageInstruction *n=mem(sizeof(*n));n->op=op;n->a=a;n->b=b;n->c=c;n->immediate=immediate;n->block=-1;push(&page_code,n);return n;
}
static int page_local(Function *f,Var *v){
    if(page_is_temp(v))fatal("page-asv2: temporário sem registrador");
    int at=page_receiver(f)?1:0;for(int i=0;i<f->vars.n;i++){Var *o=f->vars.v[i];if(o==v)return at;if(!page_is_temp(o))at+=page_width(o->ty);}
    fatal("page-asv2: local não resolvido");return 0;
}
static int page_frame_base(Function *f){return page_local_count(f)+(page_receiver(f)?1:0);}
/* Literal text lives once in the read-only data segment; the register holds (offset<<32)|length. */
static uint64_t page_text(const char *text,size_t length,Token *site){
    for(size_t at=0;at+length<=page_data.n&&length;at++)if(!memcmp(page_data.v+at,text,length))return ((uint64_t)at<<32)|length;
    if(page_data.n+length>65536)error(site,"page-asv2: textos da página excedem 64 KiB");
    size_t at=page_data.n;bytes(&page_data,text,length);page_web=true;return ((uint64_t)at<<32)|length;
}
static void page_constant(int r,uint64_t bits){page_op(1,r,0,0,(int32_t)(uint32_t)bits);page_op(23,r,0,0,(int32_t)(uint32_t)(bits>>32));}
static void page_binary(int op,int r,int right,Token *site){
    int opcode=op=='+'?2:op=='-'?3:op=='*'?4:op=='/'?5:op==T_EQ||op==T_NE?6:op=='<'||op=='>'||op==T_LE||op==T_GE?7:op=='&'?17:op=='|'?18:op=='^'?19:op==T_SHL?20:op==T_SHR?21:op=='%'?22:-1;
    if(opcode<0)error(site,"page-asv2: operador fora do perfil");
    bool reverse=op=='>'||op==T_LE;page_op(opcode,r,reverse?right:r,reverse?r:right,0);
    if(op==T_NE||op==T_LE||op==T_GE)page_op(15,r,r,0,0);
}
static void page_scalar(IRExpr *v,Function *f,int r);
static void page_value(BackendValue *v,Function *f,int r);
static int page_export_index(Function *f,Token *site){
    int at=0;for(int i=0;i<page_functions.n;i++){Function *g=((PageFunction*)page_functions.v[i])->ir->source;if(g==f)return at;if(page_exported(g))at++;}
    error(site,"page-asv2: handler não exportado");return 0;
}
static void page_copy(int to,int from,int width){for(int i=0;i<width;i++)if(to+i!=from+i)page_op(16,to+i,from+i,0,0);}
/* Arguments go to consecutive registers from r; a pair takes two. Returns the count. */
static int page_arguments(Vec *arguments,Function *f,int r){
    int at=r;for(int i=0;i<arguments->n;i++){BackendValue *a=arguments->v[i];page_value(a,f,at);at+=page_width(a->type);}return at-r;
}
static void page_room(Token *site,int r){if(r>=(page_web?32:16))error(site,page_web?"page-asv2: expressão excede 32 registradores; use locais intermediários":"page-asv2: expressão excede 16 registradores; use locais intermediários");}
static void page_lazy_begin(int op,int r,int *skip,int *end){
    *skip=page_code.n;page_op(9,r,0,0,0);*end=-1;
    if(op==T_OR){*end=page_code.n;page_op(8,0,0,0,0);((PageInstruction*)page_code.v[*skip])->immediate=page_code.n;}
}
static void page_lazy_end(int skip,int end){((PageInstruction*)page_code.v[end<0?skip:end])->immediate=page_code.n;}
static void page_scalar(IRExpr *v,Function *f,int r){
    page_room(v->site,r);
    switch(v->kind){
    case IV_CONSTANT:page_constant(r,v->value);break;
    case IV_LOCAL:page_op(16,r,page_local(f,v->local),0,0);break;
    case IV_UNARY:
        page_scalar(v->a,f,r);if(v->op=='!')page_op(15,r,r,0,0);else if(v->op=='-')page_op(25,r,r,0,0);else if(v->op=='~')page_op(24,r,r,0,0);break;
    case IV_CAST:page_scalar(v->a,f,r);if(v->type.kind==TY_BOOL){page_op(15,r,r,0,0);page_op(15,r,r,0,0);}break;
    case IV_BINARY:
        page_scalar(v->a,f,r);
        if(v->op==T_AND||v->op==T_OR){int skip,end;page_lazy_begin(v->op,r,&skip,&end);page_scalar(v->b,f,r);page_lazy_end(skip,end);}
        else{page_scalar(v->b,f,r+1);page_binary(v->op,r,r+1,v->site);}break;
    case IV_CALL:
        for(int i=0;i<v->arguments.n;i++)page_scalar(v->arguments.v[i],f,r+i);
        if(!v->arguments.n)page_constant(r,0);
        page_op(10,r,r,v->arguments.n?v->arguments.n-1:0,0)->callee=v->callee;break;
    default:error(v->site,"page-asv2: valor IR fora do perfil");
    }
}
static void page_value(BackendValue *v,Function *f,int r){
    page_room(v->site,r);
    switch(v->kind){
    case BV_SCALAR:page_scalar(v->scalar,f,r);break;
    case BV_CONSTANT:page_constant(r,v->bits);break;
    case BV_LOCAL:page_room(v->site,r+page_width(v->type)-1);page_copy(r,page_local(f,v->local),page_width(v->type));break;
    case BV_CALL:
        if(v->mode==BC_VIRTUAL||v->mode==BC_SUPER){
            if(!v->callee||!page_scalar_class(v->callee->owner))error(v->site,"page-asv2: método fora do perfil");
            page_value(v->a,f,r);int count=1+page_arguments(&v->arguments,f,r+1);
            page_op(10,r,r,count-1,0)->callee=v->callee;break;
        }
        if(v->mode!=BC_DIRECT)error(v->site,"page-asv2: chamada indireta fora do perfil");
        {int count=page_arguments(&v->arguments,f,r);
        if(page_pair_type(v->type))page_room(v->site,r+1);
        if(!count)page_constant(r,0);
        if(v->callee->foreign){int id=page_import(v->callee);page_op(12,r,r,page_import_arity(id)==2?r+1:0,id);}
        else page_op(10,r,r,count?count-1:0,0)->callee=v->callee;}break;
    case BV_BINARY:
        page_value(v->a,f,r);
        if(v->op==T_AND||v->op==T_OR){int skip,end;page_lazy_begin(v->op,r,&skip,&end);page_value(v->b,f,r);page_lazy_end(skip,end);break;}
        page_value(v->b,f,r+1);page_binary(v->op,r,r+1,v->site);break;
    case BV_UNARY:
        page_value(v->a,f,r);if(v->op=='!')page_op(15,r,r,0,0);else if(v->op=='-')page_op(25,r,r,0,0);else if(v->op=='~')page_op(24,r,r,0,0);
        else error(v->site,"page-asv2: operador fora do perfil");break;
    case BV_CAST:page_value(v->a,f,r);if(v->type.kind==TY_BOOL){page_op(15,r,r,0,0);page_op(15,r,r,0,0);}break;
    case BV_FUNCTION:if(!page_exported(v->callee))error(v->site,"page-asv2: só handlers fn(event: Event) viram valores");page_constant(r,(uint64_t)page_export_index(v->callee,v->site));break;
    case BV_SELF:if(!page_receiver(f))error(v->site,"page-asv2: self fora de método");page_op(16,r,0,0,0);break;
    case BV_STRING:page_constant(r,page_text(v->text,v->length,v->site));break;
    case BV_UTF8:page_constant(r,page_text(v->text,v->length,v->site));break;
    case BV_ADDR_LOCAL:page_room(v->site,r+page_width(v->local->ty)-1);page_copy(r,page_local(f,v->local),page_width(v->local->ty));break; /* its address stands for its value */
    case BV_ADDR_FIELD:
        page_value(v->a,f,r);
        if(page_pair_type(v->a->type)){if(v->offset!=0&&v->offset!=8)error(v->site,"page-asv2: campo de enum fora do perfil");if(v->offset==8)page_op(16,r,r+1,0,0);}
        break;
    case BV_LOAD:case BV_TAKE:page_value(v->a,f,r);break;
    case BV_NONNULL:page_value(v->a,f,r);break;
    case BV_MATERIALIZE:page_value(v->a,f,r);if(!page_is_temp(v->local))page_copy(page_local(f,v->local),r,page_width(v->local->ty));break;
    case BV_CONSTRUCT:
        if(page_pair_class(v->layout)){
            page_room(v->site,r+1);if(v->arguments.n)page_value(v->arguments.v[0],f,r+1);else page_constant(r+1,0);
            page_constant(r,(uint64_t)v->offset);break;
        }
        if(!page_scalar_class(v->layout))error(v->site,"page-asv2: construção fora do perfil");
        if(v->tagged)page_constant(r,(uint64_t)v->offset);else page_value(v->arguments.v[0],f,r);break;
    case BV_COND:{
        page_value(v->a,f,r);int skip=page_code.n;page_op(9,r,0,0,0);page_value(v->b,f,r);int end=page_code.n;page_op(8,0,0,0,0);
        ((PageInstruction*)page_code.v[skip])->immediate=page_code.n;page_value(v->c,f,r);((PageInstruction*)page_code.v[end])->immediate=page_code.n;break;
    }
    default:error(v->site,"page-asv2: BackendIR fora do perfil (%d)",v->kind);
    }
}
static void page_write(const char *path){
    for(int i=0;i<backend_functions.n;i++){BackendFunction *bf=backend_functions.v[i];if(bf->source->foreign)continue;PageFunction *f=mem(sizeof(*f));f->ir=bf;f->blocks=mem((size_t)bf->blocks.n*sizeof(int));push(&page_functions,f);}
    for(int i=0;i<page_functions.n;i++){
        PageFunction *pf=page_functions.v[i];BackendFunction *bf=pf->ir;Function *f=bf->source;pf->start=page_code.n;int r=page_frame_base(f);
        for(int j=0;j<bf->blocks.n;j++){
            BackendBlock *b=bf->blocks.v[j];pf->blocks[j]=page_code.n;
            for(int k=0;k<b->instructions.n;k++){
                BackendInstruction *op=b->instructions.v[k];
                if(op->kind==BI_STORE_LOCAL){page_value(op->value,f,r);page_copy(page_local(f,op->local),r,page_width(op->local->ty));}
                else if(op->kind==BI_EVAL)page_value(op->value,f,r);
                else if(op->kind==BI_SAVE_RETURN){if(op->value)page_value(op->value,f,r);else page_constant(r,0);}
                else if(op->kind!=BI_SITE&&op->kind!=BI_SCOPE_BEGIN&&op->kind!=BI_SCOPE_END)error(op->site,"page-asv2: instrução IR fora do perfil");
            }
            if(b->terminator==BT_RETURN)page_op(11,r,0,page_pair_type(f->result)?1:0,0);
            else if(b->terminator==BT_JUMP)page_op(8,0,0,0,0)->block=b->yes;
            else if(b->terminator==BT_BRANCH){page_value(b->condition,f,r);page_op(9,r,0,0,0)->block=b->no;page_op(8,0,0,0,0)->block=b->yes;}
            else if(b->terminator==BT_TAIL){
                int count=page_arguments(&b->arguments,f,r);
                for(int k=0;k<count;k++)page_op(16,k,r+k,0,0);page_op(8,0,0,0,0)->block=0;
            }else if(b->terminator==BT_MATCH){
                page_value(b->condition,f,r);int t=r+page_width(b->condition->type);page_room(b->condition->site,t);
                for(int k=0;k<b->cases.n;k++){BackendCase *choice=b->cases.v[k];
                    page_constant(t,(uint64_t)choice->tag);page_op(6,t,r,t,0);page_op(15,t,t,0,0);page_op(9,t,0,0,0)->block=choice->target;}
                page_op(26,0,0,0,0);
            }else page_op(26,0,0,0,0); /* explicit unreachable/missing-return trap */
        }
        for(int j=pf->start;j<page_code.n;j++){PageInstruction *op=page_code.v[j];if(op->block>=0)op->immediate=pf->blocks[op->block];}
    }
    for(int i=0;i<page_code.n;i++){PageInstruction *op=page_code.v[i];if(op->callee)op->immediate=page_function(op->callee)->start;}
    Buffer output={0};bytes(&output,page_web?"ASV3":"ASV2",4);u32(&output,(uint32_t)page_code.n);u32(&output,(uint32_t)page_function(main_function)->start);
    u32(&output,(uint32_t)page_data.n);
    if(page_web){
        /* ASV3: memory is initialized with the text segment; exports name event handlers. */
        int exports=0;Buffer table={0};
        for(int i=0;i<page_functions.n;i++){
            PageFunction *pf=page_functions.v[i];Function *source=pf->ir->source;
            if(!page_exported(source))continue;
            const char *name=source->t->text;size_t n=strlen(name);if(n>64)error(source->t,"page-asv2: nome de handler excede 64 bytes");
            if(exports==256)error(source->t,"page-asv2: limite de 256 handlers");
            u32(&table,(uint32_t)pf->start);u8(&table,(int)n);bytes(&table,name,n);exports++;
        }
        u32(&output,(uint32_t)page_data.n);u32(&output,(uint32_t)exports);
        for(int i=0;i<page_code.n;i++){PageInstruction *op=page_code.v[i];u8(&output,op->op);u8(&output,op->a);u8(&output,op->b);u8(&output,op->c);u32(&output,(uint32_t)op->immediate);}
        if(page_data.n)bytes(&output,page_data.v,page_data.n);if(table.n)bytes(&output,table.v,table.n);
    }else
    for(int i=0;i<page_code.n;i++){PageInstruction *op=page_code.v[i];u8(&output,op->op);u8(&output,op->a);u8(&output,op->b);u8(&output,op->c);u32(&output,(uint32_t)op->immediate);}
    if(page_compile_worker){
        unsigned char header[4];for(int i=0;i<4;i++)header[i]=(unsigned char)(output.n>>(i*8));
        if(fwrite(header,1,4,stdout)!=4||fwrite(output.v,1,output.n,stdout)!=output.n||fflush(stdout))fatal("page-compile-worker: saída indisponível");
        return;
    }
    protect_output(path);FILE *file=fopen(path,"wb");if(!file)fatal("não foi possível gravar %s",path);
    bool failed=fwrite(output.v,1,output.n,file)!=output.n;if(fclose(file))failed=true;if(failed)fatal("erro ao gravar %s",path);
}
