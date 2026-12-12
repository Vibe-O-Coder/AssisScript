/* Traits (alpha.19). A trait is a nominal interface: a set of method
 * signatures, optionally with default bodies.
 *
 *   trait Forma { fn area(self): int; fn nome(self): String { return "forma"; } }
 *   class Quadrado implements Forma { ... }
 *
 * - `implements` is checked against every signature (parameters, result,
 *   receiver); default bodies are parsed again as methods of each class that
 *   does not write its own, so `self` has the class type.
 * - `<T: Forma>` bounds are checked when a generic is instantiated; inside
 *   the body calls resolve on the concrete type (no dispatch cost).
 * - A trait used as a type (`f: Forma`, `Array<Forma>`) holds any object of an
 *   implementing class. The pointer is the object itself; `f.area()` calls a
 *   generated function that tests the concrete class (`is`) and calls its
 *   method (`as`), so no backend changes are needed and every class is known
 *   at compile time. Implementations must be classes for this use; structs
 *   implement traits for bounds only. */
static Class *trait_class(Type t){
    if(t.kind!=TY_OBJ||t.depth||!t.name)return NULL;Class *c=find_class(t.name);return c&&c->trait?c:NULL;
}
static Class *trait_early(Type t,Token *at){
    if(t.kind!=TY_OBJ||t.depth||!t.name)return NULL;
    Class *c=find_class(module_name(t.name,at,true));return c&&c->trait?c:NULL;
}
static Class *class_early(Class *c){
    if(!c->base_name)return NULL;return find_class(module_name(c->base_type.name,c->base_name,true));
}
static bool class_declares(Class *c,const char *name){
    for(;c;c=class_early(c))for(int i=0;i<c->own_methods.n;i++)if(same(((Function*)c->own_methods.v[i])->t->text,name))return true;
    return false;
}
/* After bind_namespaces: does the class (or a base) declare `implements trait`? */
static bool class_implements(Class *c,Class *trait){
    for(;c;c=c->base?c->base:c->base_name?find_class(c->base_type.name):NULL)
        for(int i=0;i<c->implements.n;i++){Type *t=c->implements.v[i];if(same(t->name,trait->t->text))return true;}
    return false;
}
static bool type_implements(Type t,Class *trait){
    if(!object(t)||t.depth)return false;Class *c=find_class(t.name);if(!c)return false;
    return c==trait||class_implements(c,trait);
}
static void trait_text(char **out,size_t *n,size_t *cap,const char *text){
    size_t k=strlen(text);
    if(*n+k+2>*cap){*cap=(*cap+k+2)*2;*out=realloc(*out,*cap);if(!*out)fatal("memória insuficiente");}
    memcpy(*out+*n,text,k);*n+=k;(*out)[(*n)++]=' ';(*out)[*n]=0;
}
static char *trait_helper_name(Class *trait,Function *m){
    char *name=mem(64+strlen(m->t->text));sprintf(name,"__assis_trait_%u_%s",trait->id,m->t->text);return name;
}
/* Appends the source tokens of a signature from the method name on, with
 * the receiver written as `self_: Trait` and `self` renamed in the result. */
static void trait_signature(char **out,size_t *n,size_t *cap,Class *trait,Function *m,int start,const char *name){
    trait_text(out,n,cap,"fn");trait_text(out,n,cap,name);trait_text(out,n,cap,"(");
    trait_text(out,n,cap,m->receiver_mode==3?"mut self_ :":"self_ :");trait_text(out,n,cap,trait->t->text);
    int i=start+1,depth=0;bool after_receiver=false;
    for(i++;i<tokens.n;i++){
        Token *t=tokens.v[i];
        if(t->kind=='('||t->kind=='<'||t->kind=='[')depth++;
        if(t->kind==')'&&!depth)break;
        if(t->kind==')'||t->kind=='>'||t->kind==']')depth--;
        if(t->kind==T_SHR)depth-=2;
        if(!after_receiver){if(t->kind==','&&!depth){after_receiver=true;trait_text(out,n,cap,",");}continue;}
        trait_text(out,n,cap,t->kind==T_SELF?"self_":t->text);
    }
    trait_text(out,n,cap,")");
    for(i++;i<tokens.n;i++){Token *t=tokens.v[i];if(t->kind=='{'||t->kind==';')break;trait_text(out,n,cap,t->kind==T_SELF?"self_":t->text);}
}
static void parse_generated(const char *text,SourceFile *like){
    Vec saved=tokens;int saved_cursor=cursor;SourceFile *previous=current_source;char *previous_source=source;const char *previous_filename=filename;
    SourceFile *file=mem(sizeof(*file));file->path="<traits>";file->text=(char*)text;file->state=2;file->internal=true;file->space=like?like->space:NULL;
    current_source=file;source=file->text;filename=file->path;tokens=(Vec){0};cursor=0;lex();parse();
    tokens=saved;cursor=saved_cursor;current_source=previous;source=previous_source;filename=previous_filename;
}
/* Runs after parse, before namespaces are bound. */
static void prepare_traits(void){
    bool any=false;for(int i=0;i<classes.n;i++)if(((Class*)classes.v[i])->trait)any=true;
    Vec bounded={0};for(int g=0;g<2;g++){Vec group=g?generic_classes:generic_functions;for(int i=0;i<group.n;i++)push(&bounded,group.v[i]);}
    if(!any){
        for(int i=0;i<classes.n;i++){Class *c=classes.v[i];if(!c->implements.n)continue;Type *t=c->implements.v[0];Token *at=c->implements_at.v[0];
            if(find_class(module_name(t->name,at,true))||find_generic_class(module_name(t->name,at,true)))error(at,"%s não é um trait",t->name);error(at,"trait desconhecido: %s",t->name);}
        return;
    }
    int count=classes.n;
    for(int i=0;i<count;i++){
        Class *c=classes.v[i];if(c->trait)continue;
        for(int j=0;j<c->implements.n;j++){
            Type *t=c->implements.v[j];Token *at=c->implements_at.v[j];Class *trait=trait_early(*t,at);
            if(!trait&&!find_class(module_name(t->name,at,true)))error(at,"trait desconhecido: %s",t->name);
            if(!trait)error(at,"%s não é um trait",t->name);
            for(int k=0;k<j;k++)if(trait==trait_early(*(Type*)c->implements.v[k],c->implements_at.v[k]))error(at,"trait repetido em implements: %s",t->name);
            for(int k=0;k<trait->trait_methods.n;k++){
                Function *m=trait->trait_methods.v[k];if(!m->body||class_declares(c,m->t->text))continue;
                if(c->record)error(at,"struct não recebe o método padrão %s de %s; escreva o método numa class",m->t->text,trait->t->text);
                int saved=cursor;cursor=(int)(intptr_t)trait->trait_defaults.v[k];Function *f=parse_function(c);cursor=saved;push(&c->own_methods,f);
            }
        }
    }
    /* Dispatch helpers, one per trait method, for classes that declare it. */
    size_t n=0,cap=256;char *text=mem(cap);text[0]=0;
    for(int i=0;i<count;i++){
        Class *trait=classes.v[i];if(!trait->trait)continue;
        Vec implementers={0};
        for(int j=0;j<count;j++){Class *c=classes.v[j];if(c->trait||c->record)continue;for(int k=0;k<c->implements.n;k++)if(trait_early(*(Type*)c->implements.v[k],c->implements_at.v[k])==trait)push(&implementers,c);}
        if(!implementers.n)continue;
        for(int k=0;k<trait->trait_methods.n;k++){
            Function *m=trait->trait_methods.v[k];char *name=trait_helper_name(trait,m);
            trait_signature(&text,&n,&cap,trait,m,(int)(intptr_t)trait->trait_defaults.v[k],name);trait_text(&text,&n,&cap,"{");
            char args[4096];args[0]=0;
            for(int p=0;p<m->params.n;p++){Var *v=m->params.v[p];if(strlen(args)+strlen(v->t->text)+16>sizeof(args))error(m->t,"assinatura de trait longa demais");if(p)strcat(args,", ");if(v->ownership==1){strcat(args,"move(");strcat(args,v->t->text);strcat(args,")");}else strcat(args,v->t->text);}
            bool returns=!isvoid(m->result);
            for(int j=0;j<implementers.n;j++){
                Class *c=implementers.v[j];bool last=j==implementers.n-1;
                char line[8192];
                if(last&&returns)snprintf(line,sizeof(line),"return ( self_ as %s ) . %s ( %s ) ;",c->t->text,m->t->text,args);
                else snprintf(line,sizeof(line),"if ( self_ is %s ) { %s ( self_ as %s ) . %s ( %s ) ; return ; }",c->t->text,returns?"return":"",c->t->text,m->t->text,args);
                if(returns&&!last){/* `return value; return;` is not valid: drop the extra return */
                    snprintf(line,sizeof(line),"if ( self_ is %s ) { return ( self_ as %s ) . %s ( %s ) ; }",c->t->text,c->t->text,m->t->text,args);
                }
                trait_text(&text,&n,&cap,line);
            }
            trait_text(&text,&n,&cap,"}\n");
        }
        if(n&&getenv("ASSIS_TRAIT_DEBUG"))fprintf(stderr,"%s\n",text);
        if(n){parse_generated(text,trait->t->file);n=0;text=mem(cap=256);text[0]=0;}
    }
    (void)bounded;
}
/* After layout: every class that implements a trait has each method with the
 * same signature. */
static void check_traits(void){
    for(int i=0;i<classes.n;i++){
        Class *c=classes.v[i];if(c->trait)continue;
        for(int j=0;j<c->implements.n;j++){
            Class *trait=trait_class(*(Type*)c->implements.v[j]);Token *at=c->implements_at.v[j];if(!trait)error(at,"%s não é um trait",((Type*)c->implements.v[j])->name);
            for(int k=0;k<trait->trait_methods.n;k++){
                Function *m=trait->trait_methods.v[k];Function *f=c->record?NULL:find_method(c,m->t->text,NULL);
                if(!f)error(at,"%s não implementa %s.%s",c->display?c->display:c->t->text,trait->t->text,m->t->text);
                if(f->params.n!=m->params.n)error(f->t,"%s.%s deve receber %d parâmetros como em %s",c->t->text,m->t->text,m->params.n,trait->t->text);
                for(int p=0;p<m->params.n;p++){Var *a=m->params.v[p],*b=f->params.v[p];if(!equal_type(a->ty,b->ty))error(b->t,"parâmetro %s de %s deve ser %s como em %s",b->t->text,m->t->text,type_name(a->ty),trait->t->text);}
                if(!equal_type(m->result,f->result))error(f->t,"%s deve retornar %s como em %s",m->t->text,type_name(m->result),trait->t->text);
                if(m->receiver_mode!=3&&f->receiver_mode==3)error(f->t,"%s altera self, mas %s declara self sem mut; escreva mut self no trait",m->t->text,trait->t->text);
            }
        }
    }
}
/* <T: Trait> at instantiation. */
static void check_bounds(Vec parameters,Vec arguments,Token *where,const char *name){
    for(int i=0;i<parameters.n&&i<arguments.n;i++){
        TypeParameter *p=parameters.v[i];if(!p->bound_at)continue;
        Class *trait=trait_class(p->bound);if(!trait)error(p->bound_at,"restrição %s não é um trait",type_name(p->bound));
        Type arg=*(Type*)arguments.v[i];
        if(!type_implements(arg,trait))error(where,"%s exige %s: %s, mas %s não implementa %s",name,p->t->text,trait->t->text,type_name(arg),trait->t->text);
    }
}
/* x.m(...) with x of a trait type becomes __assis_trait_N_m(x, ...). */
static bool trait_call(Node *n,Type receiver){
    Class *trait=trait_class(receiver);if(!trait)return false;
    Function *m=NULL;for(int i=0;i<trait->trait_methods.n;i++){Function *f=trait->trait_methods.v[i];if(same(f->t->text,n->a->t->text))m=f;}
    if(!m)error(n->a->t,"%s não declara o método %s",trait->t->text,n->a->t->text);
    char *name=trait_helper_name(trait,m);if(!find_fn(name))error(n->t,"nenhuma class implementa %s; não há objeto para chamar %s",trait->t->text,m->t->text);
    Node *target=n->a->a;if(owned_temporary(target))target=string_bind(target,target->t);
    Vec items={0};push(&items,target);for(int i=0;i<n->items.n;i++)push(&items,n->items.v[i]);
    Node *callee=node(N_NAME,synthetic_token(n->a->t,T_ID,name));n->a=callee;n->items=items;n->slot=0;
    return true;
}
