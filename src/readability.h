/* Readability inference (alpha.18): own/borrow modes that the author left out.
 * Runs once types are resolved and before signatures are validated.
 *   - `self` alone: borrow self, or borrow mut self when the body assigns through it.
 *   - resource parameter without a mode: borrow; borrow mut when the body assigns
 *     through it; own when the body moves it or returns it by name.
 *   - resource result without a mode: borrow from the parameter/self that every
 *     return derives from, otherwise own.
 *   - `borrow T` result without (origem): the only borrow parameter, else self.
 * Parameters are inferred only in managed functions: safe fn, methods with a
 * receiver, and (outside --legacy) unmarked functions outside the standard
 * library whose bodies use no legacy construct. */
/* Raw pointers keep their explicit contract: only managed objects, closures, files and slices. */
/* Only types that `own` would accept get an implicit mode: legacy classes
 * (methods without a receiver contract) keep plain pointer semantics. */
static bool plain_type(Type t);
static bool readability_resource(Type t){
    if(t.depth||!(pointer_like(t)||slice_type(t)))return false;
    if(slice_type(t)||closure_type(t)||equal_type(t,type_file))return true;
    Collection *c=collection_of(t);
    if(c)return plain_type(c->key)&&(!c->map||plain_type(c->value));
    Class *cls=object(t)?find_class(t.name):NULL;
    if(!cls)return false;
    /* Layout has not run yet: walk own_methods along the base chain. */
    for(Class *k=cls;k&&!k->record;k=k->base?k->base:k->base_name?find_class(k->base_name->text):NULL)
        for(int i=0;i<k->own_methods.n;i++){Function *m=k->own_methods.v[i];if(!m->receiver_mode)return false;}
    return true;
}
static Node *readability_root(Node *n){while(n&&(n->kind==N_MEMBER||n->kind==N_INDEX))n=n->a;return n;}
static bool readability_names(Node *n,Var *v){return n&&n->kind==N_NAME&&v&&v->t&&same(n->t->text,v->t->text);}
static int readability_param_index(Function *f,Node *root){
    if(!root)return -2;if(root->kind==N_SELF)return f->receiver_mode?-1:-2;
    for(int i=0;i<f->params.n;i++)if(readability_names(root,f->params.v[i]))return i;
    return -2;
}
static bool readability_legacy(Node *n){
    if(!n)return false;
    if(n->kind==N_FREE||n->kind==N_DEFER||n->kind==N_UNSAFE)return true;
    if(n->kind==N_UNARY&&(n->op=='&'||n->op=='*'))return true;
    if(n->kind==N_BUILTIN&&(n->op==T_TEXT||n->op==T_BYTES||n->op==T_C_CALLBACK))return true;
    if(n->kind==N_LET&&!n->ownership&&!n->inferred_type&&n->op!=T_CONST&&!string_type(n->decl)&&!owned_array_type(n->decl)&&!trait_class(n->decl)&&(n->decl.depth||readability_resource(n->decl)||(equal_type(n->decl,type_str)&&!n->immutable)))return true;
    if(readability_legacy(n->a)||readability_legacy(n->b)||readability_legacy(n->c)||readability_legacy(n->step))return true;
    for(int i=0;i<n->items.n;i++)if(readability_legacy(n->items.v[i]))return true;
    return false;
}
/* modes[i] collects 1 (moved), 3 (assigned through) per parameter; modes[-1] is self. */
static void readability_moved_names(Function *f,Node *n,int *modes){
    if(!n)return;
    if(n->kind==N_NAME){int i=readability_param_index(f,n);if(i>=0)modes[i]=1;}
    readability_moved_names(f,n->a,modes);readability_moved_names(f,n->b,modes);readability_moved_names(f,n->c,modes);readability_moved_names(f,n->step,modes);
    for(int i=0;i<n->items.n;i++)readability_moved_names(f,n->items.v[i],modes);
}
static void readability_scan(Function *f,Node *n,int *modes,bool *self_mut,int *returns_from,bool *returns_other){
    if(!n)return;
    /* A `move` short closure takes ownership of every parameter it mentions. */
    if(n->kind==N_NEW&&n->op==T_LAMBDA&&n->lambda_move)readability_moved_names(f,n->a,modes);
    if(n->kind==N_ASSIGN&&n->a&&n->a->kind!=N_NAME){
        int i=readability_param_index(f,readability_root(n->a));
        if(i==-1)*self_mut=true;else if(i>=0&&modes[i]!=1)modes[i]=3;
    }
    if(n->kind==N_CALL&&n->a&&n->a->kind==N_MEMBER&&n->a->a&&n->a->a->kind==N_NAME){
        /* Mutating method through a parameter: collection writes, or a class
         * method declared with borrow mut self. */
        int i=readability_param_index(f,n->a->a);
        if(i>=0&&modes[i]!=1){
            Var *v=f->params.v[i];const char *name=n->a->t->text;Collection *c=collection_of(v->ty);
            if(c){if(!same(name,"get")&&!same(name,"get_or")&&!same(name,"contains")&&!same(name,"has"))modes[i]=3;}
            else if(object(v->ty)){Class *k=find_class(v->ty.name);Function *m=NULL;for(Class *q=k;q&&!m;q=q->base)for(int j=0;j<q->own_methods.n&&!m;j++){Function *o=q->own_methods.v[j];if(same(o->t->text,name))m=o;}if(m&&m->receiver_mode==3)modes[i]=3;}
        }
    }
    if(n->kind==N_BUILTIN&&n->op==T_MOVE&&n->items.n){
        Node *a=n->items.v[0];int i=a->kind==N_NAME?readability_param_index(f,a):-2;if(i>=0)modes[i]=1;
    }
    if(n->kind==N_RETURN&&n->a){
        Node *a=n->a;
        if(a->kind==N_STR||(a->kind==N_BUILTIN&&a->op==T_UTF8&&a->items.n==1&&((Node*)a->items.v[0])->kind==N_STR)){if(*returns_from==-3)*returns_from=-5;else if(*returns_from!=-5)*returns_other=true;}
        else if(a->kind==N_SELF){if(*returns_from==-3)*returns_from=-1;else if(*returns_from!=-1)*returns_other=true;}
        else if(a->kind==N_NAME){int i=readability_param_index(f,a);if(i>=0&&f->result_mode<=1)modes[i]=1;*returns_other=true;}
        else{
            int i=(a->kind==N_MEMBER||a->kind==N_INDEX)?readability_param_index(f,readability_root(a)):-2;
            if(i==-2)*returns_other=true;
            else if(*returns_from==-3)*returns_from=i;
            else if(*returns_from!=i)*returns_other=true;
        }
    }
    readability_scan(f,n->a,modes,self_mut,returns_from,returns_other);readability_scan(f,n->b,modes,self_mut,returns_from,returns_other);
    readability_scan(f,n->c,modes,self_mut,returns_from,returns_other);readability_scan(f,n->step,modes,self_mut,returns_from,returns_other);
    for(int i=0;i<n->items.n;i++)readability_scan(f,n->items.v[i],modes,self_mut,returns_from,returns_other);
}
static bool readability_stdlib(Token *t){
    const char *p=t&&t->file?t->file->path:NULL;
    return p&&(strstr(p,"/stdlib/")||strstr(p,"\\stdlib\\"));
}
static void apply_implicit_receiver(Function *f){
    if(f->foreign||!f->body||!f->implicit_receiver)return;
    int n=f->params.n;int *slots=mem(sizeof(int)*(size_t)(n+1)),*modes=slots+1;bool self_mut=false,returns_other=false;int returns_from=-3;
    readability_scan(f,f->body,modes,&self_mut,&returns_from,&returns_other);
    if(self_mut)f->receiver_mode=3;
}
static void apply_implicit_modes(Function *f){
    if(f->foreign||!f->body)return;
    int n=f->params.n;int *slots=mem(sizeof(int)*(size_t)(n+1)),*modes=slots+1;bool self_mut=false,returns_other=false;int returns_from=-3;
    readability_scan(f,f->body,modes,&self_mut,&returns_from,&returns_other);
    /* Methods without a receiver are legacy (collection templates included). */
    if(f->owner&&!f->receiver_mode)return;
    /* A slice<byte> result whose every return is a text literal borrows the
     * program image: same as writing borrow(static). */
    if(!returns_other&&returns_from==-5&&slice_type(f->result)&&(!f->result_mode||(f->result_mode==2&&f->result_from==-2))){f->result_mode=2;f->result_from=ORIGIN_STATIC;}
    bool managed=f->safe||(safe_entry&&!f->explicit_unsafe&&!f->pure&&!readability_stdlib(f->t)&&!readability_legacy(f->body));
    if(managed)for(int i=0;i<n;i++){
        Var *v=f->params.v[i];if(v->implicit_mode!=-1||!readability_resource(v->ty))continue;
        v->ownership=modes[i]?modes[i]:2;v->implicit_mode=v->ownership;
    }
    /* pure fn reads its slices: an unmarked slice parameter is a shared borrow. */
    if(f->pure)for(int i=0;i<n;i++){Var *v=f->params.v[i];if(v->implicit_mode==-1&&slice_type(v->ty)){v->ownership=2;v->implicit_mode=2;}}
    if(managed&&!f->result_mode&&readability_resource(f->result)){
        int from=returns_other?-2:returns_from==-3?-2:returns_from;
        int mode=from==-1?f->receiver_mode:from>=0?((Var*)f->params.v[from])->ownership:0;
        if(from!=-2&&mode>=2){f->result_mode=2;f->result_from=from;}else f->result_mode=1;
    }
    if(f->result_mode>=2&&f->result_from==-2){
        int found=-2,count=0;
        for(int i=0;i<n;i++){Var *v=f->params.v[i];if(v->ownership>=2&&readability_resource(v->ty)){found=i;count++;}}
        if(count==1)f->result_from=found;
        else if(!count&&f->receiver_mode)f->result_from=-1;
        else error(f->t,"retorno borrow sem origem é ambíguo; escreva borrow(nome) com o parâmetro de origem");
    }
}
