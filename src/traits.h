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
typedef struct { char *name;Vec params;int start,end;bool used,exported; } TraitTemplate;
typedef struct { char *mangled,*template;Vec args; } TraitInstance;      /* args: char* texts */
typedef struct { Token *param;char *template;Vec args;Token *at; } TraitBound; /* args: char* texts */
static Vec trait_templates,trait_instances,trait_bounds,trait_arg_tokens,trait_arg_names,trait_template_files;
static const char *last_segment(const char *name){const char *p=strrchr(name,':');return p?p+1:name;}
/* Runs after parse, before namespaces are bound. */
static const char *trait_label(Class *trait){return trait->display?trait->display:trait->t->text;}
static void label_trait_instances(void);
static void prepare_traits(void){
    label_trait_instances();
    bool any=false;for(int i=0;i<classes.n;i++)if(((Class*)classes.v[i])->trait)any=true;
    Vec bounded={0};for(int g=0;g<2;g++){Vec group=g?generic_classes:generic_functions;for(int i=0;i<group.n;i++)push(&bounded,group.v[i]);}
    Vec implementing={0};for(int i=0;i<classes.n;i++)push(&implementing,classes.v[i]);for(int i=0;i<generic_classes.n;i++)push(&implementing,generic_classes.v[i]);
    if(!any){
        for(int i=0;i<implementing.n;i++){Class *c=implementing.v[i];if(!c->implements.n)continue;Type *t=c->implements.v[0];Token *at=c->implements_at.v[0];
            if(find_class(module_name(t->name,at,true))||find_generic_class(module_name(t->name,at,true)))error(at,"%s não é um trait",t->name);error(at,"trait desconhecido: %s",t->name);}
        return;
    }
    int count=classes.n;
    for(int i=0;i<implementing.n;i++){
        Class *c=implementing.v[i];if(c->trait)continue;
        for(int j=0;j<c->implements.n;j++){
            Type *t=c->implements.v[j];Token *at=c->implements_at.v[j];Class *trait=trait_early(*t,at);
            if(!trait&&!find_class(module_name(t->name,at,true)))error(at,"trait desconhecido: %s",t->name);
            if(!trait)error(at,"%s não é um trait",t->name);
            for(int k=0;k<j;k++)if(trait==trait_early(*(Type*)c->implements.v[k],c->implements_at.v[k]))error(at,"trait repetido em implements: %s",t->name);
            if(c->type_params.n){
                /* Comparavel<T> with the class's own T would need one trait per
                 * instance; only concrete arguments are supported. */
                for(int m=0;m<trait_instances.n;m++){
                    TraitInstance *in=trait_instances.v[m];if(!same(in->mangled,last_segment(t->name)))continue;
                    for(int a=0;a<in->args.n;a++)for(int q=0;q<c->type_params.n;q++){
                        const char *param=((TypeParameter*)c->type_params.v[q])->t->text,*arg=in->args.v[a];
                        for(const char *hit=strstr(arg,param);hit;hit=strstr(hit+1,param)){
                            size_t len=strlen(param);bool start=hit==arg||!(isalnum((unsigned char)hit[-1])||hit[-1]=='_'),end=!(isalnum((unsigned char)hit[len])||hit[len]=='_');
                            if(start&&end)error(at,"classe genérica ainda não implementa %s com o próprio parâmetro %s; use um tipo concreto (ex.: %s<int>)",trait_label(trait),param,in->template);
                        }
                    }
                }
                for(int k=0;k<trait->trait_methods.n;k++){Function *m=trait->trait_methods.v[k];if(!m->body&&!class_declares(c,m->t->text))error(at,"%s não implementa %s.%s",c->t->text,trait_label(trait),m->t->text);}
            }
            for(int k=0;k<trait->trait_methods.n;k++){
                Function *m=trait->trait_methods.v[k];if(!m->body||class_declares(c,m->t->text))continue;
                if(c->record)error(at,"struct não recebe o método padrão %s de %s; escreva o método numa class",m->t->text,trait_label(trait));
                /* A generic class parses the default body with its own type
                 * parameters in scope; instances clone it like any method. */
                int saved=cursor;Vec previous=type_parameters;type_parameters=c->type_params;cursor=(int)(intptr_t)trait->trait_defaults.v[k];Function *f=parse_function(c);cursor=saved;type_parameters=previous;push(&c->own_methods,f);
            }
        }
    }
    /* Dispatch helpers, one per trait method, for classes that declare it. */
    size_t n=0,cap=256;char *text=mem(cap);text[0]=0;
    for(int i=0;i<count;i++){
        Class *trait=classes.v[i];if(!trait->trait)continue;
        Vec implementers={0},generics={0};
        for(int j=0;j<count;j++){Class *c=classes.v[j];if(c->trait||c->record)continue;for(int k=0;k<c->implements.n;k++)if(trait_early(*(Type*)c->implements.v[k],c->implements_at.v[k])==trait)push(&implementers,c);}
        for(int j=0;j<generic_classes.n;j++){Class *c=generic_classes.v[j];if(c->record)continue;for(int k=0;k<c->implements.n;k++)if(trait_early(*(Type*)c->implements.v[k],c->implements_at.v[k])==trait)push(&generics,c);}
        if(!implementers.n&&!generics.n)continue;
        for(int k=0;k<trait->trait_methods.n;k++){
            Function *m=trait->trait_methods.v[k];char *name=trait_helper_name(trait,m);
            trait_signature(&text,&n,&cap,trait,m,(int)(intptr_t)trait->trait_defaults.v[k],name);trait_text(&text,&n,&cap,"{");
            char args[4096];args[0]=0;
            for(int p=0;p<m->params.n;p++){Var *v=m->params.v[p];if(strlen(args)+strlen(v->t->text)+16>sizeof(args))error(m->t,"assinatura de trait longa demais");if(p)strcat(args,", ");if(v->ownership==1){strcat(args,"move(");strcat(args,v->t->text);strcat(args,")");}else strcat(args,v->t->text);}
            bool returns=!isvoid(m->result);
            /* Generic implementers: one placeholder branch (is/as the trait
             * itself), cloned per concrete instance by finish_trait_helpers
             * once every instance exists. */
            if(generics.n){
                char line[8192];
                snprintf(line,sizeof(line),"if ( self_ is %s ) { %s ( self_ as %s ) . %s ( %s ) ; %s }",trait->t->text,returns?"return":"",trait->t->text,m->t->text,args,returns?"":"return ;");
                trait_text(&text,&n,&cap,line);
            }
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
            if(generics.n&&!implementers.n)trait_text(&text,&n,&cap,"assert ( false ) ;");
            trait_text(&text,&n,&cap,"}\n");
        }
        if(n&&getenv("ASSIS_TRAIT_DEBUG"))fprintf(stderr,"%s\n",text);
        if(n){
            int before=all_functions.n;parse_generated(text,trait->t->file);n=0;text=mem(cap=256);text[0]=0;
            if(generics.n)for(int f=before;f<all_functions.n;f++){Function *h=all_functions.v[f];h->trait_helper=true;h->trait_generics=generics;}
        }
    }
    (void)bounded;
}
/* Called by check() after every other body: generic implementers become one
 * branch per concrete instance, in front of the placeholder, which is dropped. */
static void finish_trait_helper(Function *h){
    Node *body=h->body,*placeholder=body->items.v[0];Vec items={0};
    Class *last=NULL;
    for(int g=0;g<h->trait_generics.n;g++){
        Class *generic=h->trait_generics.v[g];
        for(int i=0;i<struct_instances.n;i++){
            Class *c=struct_instances.v[i];if(c->generic!=generic)continue;
            Node *branch=clone_node(placeholder);branch->a->decl=class_type(c);
            Node *call=((Node*)branch->b->items.v[0])->a;Node *cast=call->a->a;cast->decl=class_type(c);
            push(&items,branch);last=c;
        }
    }
    (void)last;
    for(int i=1;i<body->items.n;i++)push(&items,body->items.v[i]);
    body->items=items;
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
                if(!f)error(at,"%s não implementa %s.%s",c->display?c->display:c->t->text,trait_label(trait),m->t->text);
                if(f->params.n!=m->params.n)error(f->t,"%s.%s deve receber %d parâmetros como em %s",c->t->text,m->t->text,m->params.n,trait_label(trait));
                for(int p=0;p<m->params.n;p++){Var *a=m->params.v[p],*b=f->params.v[p];if(!equal_type(a->ty,b->ty))error(b->t,"parâmetro %s de %s deve ser %s como em %s",b->t->text,m->t->text,type_name(a->ty),trait_label(trait));}
                if(!equal_type(m->result,f->result))error(f->t,"%s deve retornar %s como em %s",m->t->text,type_name(m->result),trait_label(trait));
                if(m->receiver_mode!=3&&f->receiver_mode==3)error(f->t,"%s altera self, mas %s declara self sem mut; escreva mut self no trait",m->t->text,trait_label(trait));
            }
        }
    }
}

/* Generic traits: `trait Comparavel<T> { fn compare(self, other: T): int; }`.
 * Expanded on tokens before parse, like a template: every use `Comparavel<X>`
 * becomes a concrete trait `Comparavel__X` (T replaced by X) declared where the
 * template was, so implements, trait-typed values and dispatch work unchanged.
 * A bound `<T: Comparavel<T>>` is removed from the tokens and checked when the
 * generic is instantiated: the argument's class must implement the instance
 * with T replaced by the argument. Runs before scan_namespaces, so instances
 * live in the template's namespace (and repeat its `public`); the argument
 * tokens keep their own file, so their names resolve where they were written. */
static Token *token_clone(Token *t,int kind,const char *text){Token *c=mem(sizeof(*c));*c=*t;c->kind=kind;if(text)c->text=copy(text,strlen(text));return c;}
static TraitTemplate *trait_template(const char *name){for(int i=0;i<trait_templates.n;i++){TraitTemplate *t=trait_templates.v[i];if(same(t->name,name))return t;}return NULL;}
/* Reads `< a, b >` at tokens[*at] (which is '<'); each argument becomes a
 * text and a token list. T_SHR closing two levels is split. */
static bool trait_args(Vec *in,int *at,Vec *texts,Vec *lists){
    int i=*at+1,depth=0;Vec current={0};char buf[512];buf[0]=0;
    for(;i<in->n;i++){
        Token *t=in->v[i];
        if(t->kind==T_EOF||t->kind==T_FILE_END||t->kind=='{'||t->kind==';')return false;
        if(!depth&&(t->kind==','||t->kind=='>'||(t->kind==T_SHR))){
            if(!current.n)return false;push(texts,copy(buf,strlen(buf)));Vec *list=mem(sizeof(*list));*list=current;push(lists,list);current=(Vec){0};buf[0]=0;
            if(t->kind==',')continue;
            if(t->kind==T_SHR){Token *rest=token_clone(t,'>',">");in->v[i]=rest;*at=i;return true;}
            *at=i+1;return true;
        }
        if(t->kind=='<')depth++;
        if(t->kind=='>')depth--;
        if(t->kind==T_SHR){if(depth<2)return false;depth-=2;}
        push(&current,t);if(strlen(buf)+strlen(t->text)+1<sizeof(buf))strcat(buf,t->text);
    }
    return false;
}
static char *trait_mangle(const char *name,Vec texts){
    char buf[1024];snprintf(buf,sizeof(buf),"%s_",name);
    for(int i=0;i<texts.n;i++){strncat(buf,"_",sizeof(buf)-strlen(buf)-1);for(const char *c=texts.v[i];*c&&strlen(buf)+2<sizeof(buf);c++){size_t at=strlen(buf);buf[at]=isalnum((unsigned char)*c)?*c:'_';buf[at+1]=0;}}
    return copy(buf,strlen(buf));
}
static Vec *trait_instance_tokens;
/* One token of `in` at i: a use `Name<args>` of a template becomes the
 * instance name (declaring the instance on first use) or, in a type-parameter
 * list, a bound. Instance bodies are expanded again, so a generic trait may
 * use another one (`fn antes(self, outro: Comparavel<T>)`). Returns the last
 * index consumed. */
static int trait_use(Vec *in,int i,Vec *out,int depth){
    Token *t=in->v[i];
    if(t->kind==T_ID&&trait_template(t->text)&&!(i+1<in->n&&((Token*)in->v[i+1])->kind=='<'))error(t,"trait genérico %s exige argumentos de tipo: %s<...>",t->text,t->text);
    TraitTemplate *tt=t->kind==T_ID&&i+1<in->n&&((Token*)in->v[i+1])->kind=='<'?trait_template(t->text):NULL;
    if(!tt){push(out,t);return i;}
    int at=i+1;Vec texts={0},lists={0};
    if(!trait_args(in,&at,&texts,&lists))error(t,"argumentos de %s<...> incompletos",tt->name);
    if(texts.n!=tt->params.n)error(t,"%s espera %d argumento(s) de tipo",tt->name,tt->params.n);
    tt->used=true;
    /* Bound position: `<... P : Name<...>` inside a type-parameter list. */
    bool bound=out->n>=3&&((Token*)out->v[out->n-1])->kind==':'&&((Token*)out->v[out->n-2])->kind==T_ID&&(((Token*)out->v[out->n-3])->kind=='<'||((Token*)out->v[out->n-3])->kind==',');
    /* `f(a: int, b: Comparavel<int>)` has the same shape: a bound needs the
     * innermost open bracket to be the '<' of a type-parameter list. */
    if(bound){
        int level=0;bool angle=false;
        for(int k=out->n-3;k>=0;k--){
            int kind=((Token*)out->v[k])->kind;
            if(kind==')'||kind=='>'||kind==']'||kind=='}')level++;
            else if(kind==T_SHR)level+=2;
            else if(kind=='('||kind=='<'||kind=='['||kind=='{'){if(level){level--;continue;}angle=kind=='<';break;}
        }
        bound=angle;
    }
    if(bound){
        TraitBound *b=mem(sizeof(*b));b->param=out->v[out->n-2];b->template=tt->name;b->args=texts;b->at=t;push(&trait_bounds,b);
        out->n--;/* drop ':' */ return at-1;
    }
    char *mangled=trait_mangle(tt->name,texts);
    bool known=false;for(int k=0;k<trait_instances.n;k++)if(same(((TraitInstance*)trait_instances.v[k])->mangled,mangled))known=true;
    if(!known){
        if(depth>=32)error(t,"traits genéricos aninhados demais (32 níveis) ao expandir %s",tt->name);
        TraitInstance *instance=mem(sizeof(*instance));instance->mangled=mangled;instance->template=tt->name;instance->args=texts;push(&trait_instances,instance);
        int index=0;for(int k=0;k<trait_templates.n;k++)if(trait_templates.v[k]==tt)index=k;
        Vec body={0};
        int start=tt->start+3;while(((Token*)tokens.v[start])->kind!='{')start++;
        for(int k=start;k<=tt->end;k++){
            Token *b=tokens.v[k];int p=-1;
            if(b->kind==T_ID)for(int q=0;q<tt->params.n;q++)if(same(b->text,tt->params.v[q]))p=q;
            if(p<0){push(&body,token_clone(b,b->kind,NULL));continue;}
            Vec *list=lists.v[p];for(int q=0;q<list->n;q++){Token *a=list->v[q];Token *c=token_clone(a,a->kind,NULL);c->line=b->line;c->col=b->col;push(&body,c);push(&trait_arg_tokens,c);}
        }
        Vec expanded={0};
        for(int k=0;k<body.n;k++)k=trait_use(&body,k,&expanded,depth+1);
        Vec *dst=&trait_instance_tokens[index];Token *head=tokens.v[tt->start];
        if(tt->exported)push(dst,tokens.v[tt->start-1]);push(dst,head);push(dst,token_clone(tokens.v[tt->start+1],T_ID,mangled));
        for(int k=0;k<expanded.n;k++)push(dst,expanded.v[k]);
        free(body.v);free(expanded.v);
    }
    push(out,token_clone(t,T_ID,mangled));return at-1;
}
static void expand_generic_traits(void){
    /* 1. Templates. */
    for(int i=0;i+2<tokens.n;i++){
        Token *t=tokens.v[i],*name=tokens.v[i+1],*open=tokens.v[i+2];
        if(t->kind!=T_ID||!same(t->text,"trait")||name->kind!=T_ID||open->kind!='<')continue;
        TraitTemplate *tt=mem(sizeof(*tt));tt->name=name->text;tt->start=i;tt->exported=i>0&&((Token*)tokens.v[i-1])->kind==T_PUBLIC;push(&trait_template_files,name->file);int k=i+3;
        while(k<tokens.n){Token *p=tokens.v[k++];if(p->kind!=T_ID)error(p,"parâmetro de trait genérico deve ser um nome");push(&tt->params,p->text);Token *sep=tokens.v[k++];if(sep->kind=='>')break;if(sep->kind!=',')error(sep,"esperado , ou > nos parâmetros do trait");}
        if(k>=tokens.n||((Token*)tokens.v[k])->kind!='{')error(name,"trait genérico exige { métodos }");
        int depth=0;for(;k<tokens.n;k++){Token *p=tokens.v[k];if(p->kind=='{')depth++;if(p->kind=='}'&&!--depth)break;}
        if(k>=tokens.n)error(name,"trait sem }");tt->end=k;
        if(trait_template(tt->name))error(name,"trait %s declarado duas vezes",tt->name);
        push(&trait_templates,tt);i=k;
    }
    if(!trait_templates.n)return;
    /* 2. Uses: rewrite `Name<args>` (outside templates) and collect instances. */
    Vec out={0};trait_instance_tokens=mem(sizeof(Vec)*trait_templates.n);
    for(int i=0;i<tokens.n;i++){
        Token *t=tokens.v[i];
        TraitTemplate *inside=NULL;for(int k=0;k<trait_templates.n;k++){TraitTemplate *tt=trait_templates.v[k];if(i>=tt->start&&i<=tt->end)inside=tt;}
        if(inside){push(&out,t);continue;}
        i=trait_use(&tokens,i,&out,0);
    }
    Vec *instance_tokens=trait_instance_tokens;
    /* 3. Replace each template by its instances. */
    Vec result={0};
    for(int i=0;i<out.n;i++){
        Token *t=out.v[i];int which=-1;
        for(int k=0;k<trait_templates.n;k++){TraitTemplate *tt=trait_templates.v[k];if(t==tokens.v[tt->start])which=k;}
        if(which<0){push(&result,t);continue;}
        TraitTemplate *tt=trait_templates.v[which];
        if(tt->exported&&result.n)result.n--;/* each instance carries its own public */
        for(int k=0;k<instance_tokens[which].n;k++)push(&result,instance_tokens[which].v[k]);
        while(i<out.n&&out.v[i]!=tokens.v[tt->end])i++;
    }
    free(out.v);tokens=result;
}
/* `<T: Name<...>>` from expand_generic_traits, at instantiation. */
static void check_template_bounds(Vec parameters,Vec arguments,Token *where,const char *name){
    for(int i=0;i<parameters.n&&i<arguments.n;i++){
        TypeParameter *p=parameters.v[i];
        for(int b=0;b<trait_bounds.n;b++){
            TraitBound *bound=trait_bounds.v[b];if(bound->param!=p->t)continue;
            Type arg=*(Type*)arguments.v[i];
            /* Expected instance arguments, with type parameters replaced. */
            Vec expected={0};
            for(int a=0;a<bound->args.n;a++){
                const char *text=bound->args.v[a];int q=-1;
                for(int k=0;k<parameters.n;k++)if(same(((TypeParameter*)parameters.v[k])->t->text,text))q=k;
                push(&expected,(void*)(q>=0&&q<arguments.n?last_segment(type_name(*(Type*)arguments.v[q])):last_segment(text)));
            }
            bool ok=false;Class *c=object(arg)&&!arg.depth?find_class(arg.name):NULL;
            for(;c&&!ok;c=c->base)
                for(int k=0;k<c->implements.n&&!ok;k++){
                    const char *implemented=last_segment(((Type*)c->implements.v[k])->name);
                    for(int m=0;m<trait_instances.n;m++){
                        TraitInstance *in=trait_instances.v[m];if(!same(in->mangled,implemented)||!same(in->template,bound->template)||in->args.n!=expected.n)continue;
                        bool all=true;for(int a=0;a<expected.n;a++)if(!same(last_segment(in->args.v[a]),expected.v[a]))all=false;
                        if(all)ok=true;
                    }
                }
            if(!ok){
                char want[512];want[0]=0;for(int a=0;a<expected.n;a++){if(a)strncat(want,", ",sizeof(want)-strlen(want)-1);strncat(want,expected.v[a],sizeof(want)-strlen(want)-1);}
                error(where,"%s exige %s: %s<%s>, mas %s não implementa %s<%s>",name,p->t->text,bound->template,want,type_name(arg),bound->template,want);
            }
            free(expected.v);
        }
    }
}
/* <T: Trait> at instantiation. */
static void check_bounds(Vec parameters,Vec arguments,Token *where,const char *name){
    if(trait_bounds.n)check_template_bounds(parameters,arguments,where,name);
    for(int i=0;i<parameters.n&&i<arguments.n;i++){
        TypeParameter *p=parameters.v[i];if(!p->bound_at)continue;
        Class *trait=trait_class(p->bound);if(!trait)error(p->bound_at,"restrição %s não é um trait",type_name(p->bound));
        Type arg=*(Type*)arguments.v[i];
        if(!type_implements(arg,trait))error(where,"%s exige %s: %s, mas %s não implementa %s",name,p->t->text,trait_label(trait),type_name(arg),trait_label(trait));
    }
}
/* x.m(...) with x of a trait type becomes __assis_trait_N_m(x, ...). */
static bool trait_call(Node *n,Type receiver){
    Class *trait=trait_class(receiver);if(!trait)return false;
    Function *m=NULL;for(int i=0;i<trait->trait_methods.n;i++){Function *f=trait->trait_methods.v[i];if(same(f->t->text,n->a->t->text))m=f;}
    if(!m)error(n->a->t,"%s não declara o método %s",trait_label(trait),n->a->t->text);
    char *name=trait_helper_name(trait,m);if(!find_fn(name))error(n->t,"nenhuma class implementa %s; não há objeto para chamar %s",trait_label(trait),m->t->text);
    Node *target=n->a->a;if(owned_temporary(target))target=string_bind(target,target->t);
    Vec items={0};push(&items,target);for(int i=0;i<n->items.n;i++)push(&items,n->items.v[i]);
    Node *callee=node(N_NAME,synthetic_token(n->a->t,T_ID,name));n->a=callee;n->items=items;n->slot=0;
    return true;
}

/* Error messages show `Name<args>` instead of the mangled instance name. */
static void label_trait_instances(void){
    for(int i=0;i<trait_instances.n;i++){
        TraitInstance *in=trait_instances.v[i];size_t n=strlen(in->template)+3;
        for(int k=0;k<in->args.n;k++)n+=strlen(in->args.v[k])+2;
        char *label=mem(n);strcpy(label,in->template);strcat(label,"<");
        for(int k=0;k<in->args.n;k++){if(k)strcat(label,", ");strcat(label,in->args.v[k]);}strcat(label,">");
        for(int k=0;k<classes.n;k++){Class *c=classes.v[k];const char *name=c->t->text,*tail=strrchr(name,':');if(c->trait&&(same(name,in->mangled)||(tail&&same(tail+1,in->mangled))))c->display=label;}
    }
}
/* After scan_namespaces: a type argument written in a namespaced module
 * (`Comparavel<Ponto>` inside `namespace app`) is copied into the template's
 * module, so its name is qualified here to keep meaning `app::Ponto`. */
static void qualify_trait_args(void){
    for(int i=0;i<trait_arg_tokens.n;i++){
        Token *t=trait_arg_tokens.v[i];if(t->kind!=T_ID||strstr(t->text,"::")||!t->file||!t->file->space)continue;
        char *local=qualified_name(t->file->space,t->text);
        for(int k=0;k<module_symbols.n;k++){ModuleSymbol *m=module_symbols.v[k];if(m->type&&same(m->qualified,local)){t->text=m->qualified;push(&trait_arg_names,m->qualified);break;}}
        free(local);
    }
}
/* A private class given as argument (`Comparavel<Ponto>`) may appear in the
 * instance, which lives in the template's module. */
static bool trait_arg_visible(const char *qualified,Token *where){
    bool named=false;for(int i=0;i<trait_arg_names.n;i++)if(same(trait_arg_names.v[i],qualified))named=true;
    if(!named||!where)return false;
    for(int i=0;i<trait_template_files.n;i++)if(trait_template_files.v[i]==where->file)return true;
    return false;
}
