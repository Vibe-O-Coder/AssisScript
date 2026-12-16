/* Affine places and lexical loans. Contracts are checked on every concrete
 * function, including indirect calls. Raw legacy references remain separate. */
static Vec memory_scope,memory_places,memory_temps;
static int memory_loop,owned_shape_depth;
static bool resource_type(Type t){return pointer_like(t)||slice_type(t)||equal_type(t,type_str);}
static bool plain_type(Type t){return numeric(t)||floating(t)||equal_type(t,type_bool)||equal_type(t,type_str)||(function_value(t)&&!closure_type(t))||value_type(t);}
static bool has_owned_fields(Class *c){if(c->tagged&&!c->value)return true;for(int i=0;i<c->fields.n;i++)if(((Field*)c->fields.v[i])->owned)return true;return false;}
static void owned_type(Type t,Token *where){
    if(slice_type(t))return; /* Borrowed inline descriptor, never an owner. */
    if(value_type(t))error(where,"valor Copy não aceita own; use let ou val");
    if(closure_type(t))return;
    if(equal_type(t,type_file))return;
    if(t.depth){if(t.depth!=1||!plain_type(pointed(t))||equal_type(pointed(t),type_str)||function_value(pointed(t)))error(where,"own buffer aceita elementos int, byte ou bool");return;}
    Collection *c=collection_of(t);
    /* The trusted collection templates build keys()/values() in an own local
     * for every element type; the caller's binding is still checked here. */
    if(c){if((!plain_type(c->key)||(c->map&&!plain_type(c->value)))&&!(where&&where->file&&where->file->internal))error(where,"own coleção exige elementos escalares ou text de vida externa");return;}
    Class *cls=object(t)?find_class(t.name):NULL;
    if(!cls)error(where,"own aceita buffers, coleções escalares e structs; classes exigem contrato de destruição");
    if(!cls->record)for(int i=0;i<cls->methods.n;i++){Function *f=cls->methods.v[i];if(!f->receiver_mode)error(where,"classes own exigem contrato de receptor em todos os métodos");}
    if(cls->owned_state)return;if(++owned_shape_depth>256)error(where,"limite de 256 níveis de recursos compostos excedido");cls->owned_state=1;
    for(int i=0;i<cls->variants.n;i++){Variant *v=cls->variants.v[i];for(int j=0;j<v->fields.n;j++){Field *f=v->fields.v[j];if(f->owned)owned_type(f->ty,f->t);}}
    for(int i=0;i<cls->fields.n;i++){Field *f=cls->fields.v[i];if(f->owned)owned_type(f->ty,f->t);else if(cls->closure&&f->borrowed){if(!resource_type(f->ty))error(f->t,"captura borrow exige referência gerenciada");}else if(cls->closure?!pure_value(f->ty):!plain_type(f->ty))error(where,"own struct exige campos escalares ou campos own explícitos; captura val exige Copy");}
    cls->owned_state=2;owned_shape_depth--;
}
/* Shared stand-in for program data: borrow(static) results derive from it. */
static Token static_data_token={.text="static"};
static Var static_data_place={.t=&static_data_token,.ownership=2,.static_text=true};
static TypeRef *call_contract(Node *n){return n->fn?function_type(n->fn).ref:n->a->ty.ref;}
static Var *memory_handle(Var *v){while(v&&v->parent)v=v->parent;return v;}
static Var *memory_root(Var *v){v=memory_handle(v);while(v&&v->root)v=memory_handle(v->root);return v;}
static Var *memory_place(Node *n){
    if(!n)return NULL;
    if(n->kind==N_SELF)return checking->receiver;
    if(n->kind==N_NAME)return n->var&&(n->var->ownership||n->var->deferred)?n->var:NULL;
    if(n->kind==N_MEMBER&&n->field&&n->field->owned){
        Var *parent=memory_place(n->a);if(!parent)return NULL;
        if(n->place)return n->place;
        for(int i=0;i<memory_places.n;i++){Var *v=memory_places.v[i];if(v->parent==parent&&v->field_slot==n->slot)return n->place=v;}
        Var *v=mem(sizeof(*v));v->t=n->t;v->ty=n->ty;v->ownership=1;v->parent=parent;v->field_slot=n->slot;v->reg=-1;push(&memory_places,v);return n->place=v;
    }
    return NULL;
}
static Var *managed_origin(Node *n){
    if(n&&n->kind==N_BUILTIN&&n->op==T_UTF8)return n->place;
    if(!n)return NULL;Var *v=memory_place(n);if(v)return v;
    if(n->kind==N_CALL){TypeRef *r=call_contract(n);if(r->result_mode>=2&&r->result_from==-3)return &static_data_place;return r->result_mode>=2?managed_origin(r->result_from==-1?(r->closure?n->a:n->a->a):n->items.v[r->result_from]):NULL;}
    if(n->kind==N_NEW||n->kind==N_ARRAY)return NULL;
    v=managed_origin(n->a);if(v)return v;v=managed_origin(n->b);if(v)return v;
    for(int i=0;i<n->items.n;i++){v=managed_origin(n->items.v[i]);if(v)return v;}return NULL;
}
static void collect_places(Node *n){
    if(!n)return;collect_places(n->a);collect_places(n->b);collect_places(n->c);collect_places(n->step);
    for(int i=0;i<n->items.n;i++)collect_places(n->items.v[i]);(void)memory_place(n);
}
static bool descendant(Var *v,Var *parent){for(;v;v=v->parent)if(v==parent)return true;return false;}
static void memory_alive(Var *v,Token *t,bool whole){
    for(Var *p=v;p;p=p->parent)if(p->moved)error(t,"uso de proprietário movido ou liberado: %s",p->t->text);
    for(Var *p=memory_handle(v);p&&p->root;p=memory_handle(p->root))if(p->root->moved)error(t,"uso de proprietário movido ou liberado");
    if(whole)for(int i=0;i<memory_places.n;i++){Var *p=memory_places.v[i];if(p->moved&&descendant(p,v))error(t,"uso de proprietário parcialmente movido: %s",v->t->text);}
}
/* Loans live on the place they borrow (a field place or a root binding), so
 * `self.a` and `self.b` can be borrowed at the same time. A loan conflicts with
 * loans on the same place, on an enclosing place, or (for whole uses) on a
 * place inside it. The receiver mode of a non-mut borrow stays on the handle. */
static bool loan_conflict(Var *v,bool whole,bool shared_too){
    for(Var *p=v;p;p=p->parent)if(p->exclusive||(shared_too&&p->shared))return true;
    if(whole)for(int i=0;i<memory_places.n;i++){Var *p=memory_places.v[i];if(p!=v&&descendant(p,v)&&(p->exclusive||(shared_too&&p->shared)))return true;}
    return false;
}
/* A pinned place holds the address an assignment is about to store into:
 * only replacing it (or something inside it) as a whole is a conflict. */
static bool loan_pinned(Var *v){if(v->pinned)return true;for(int i=0;i<memory_places.n;i++){Var *p=memory_places.v[i];if(p->pinned&&descendant(p,v))return true;}return false;}
static void memory_access(Var *v,Token *t,bool write,bool whole){
    if(!v||v->deferred)return;memory_alive(v,t,whole);Var *h=memory_handle(v);
    if(loan_conflict(v,whole,false))error(t,"borrow incompatível: proprietário possui borrow mut ativo: %s",h->t->text);
    if(write&&(h->ownership==2||loan_conflict(v,whole,true)||(whole&&loan_pinned(v))))error(t,"mutação exige acesso exclusivo; há borrow ativo");
}
static void loan_add(Var *v,int mode,Token *t,bool temporary){
    if(!v||v->deferred)error(t,"borrow exige o nome de um own ou borrow gerenciado");
    Var *h=memory_handle(v);memory_alive(v,t,true);
    if(loan_conflict(v,true,mode==3)||(mode==3&&(h->ownership==2||loan_pinned(v))))error(t,"borrow incompatível com empréstimo ativo");
    if(mode==2)v->shared++;else v->exclusive=true;
    if(temporary){push(&memory_temps,v);push(&memory_temps,(void*)(intptr_t)mode);}
}
static void loans_end(int from){
    while(memory_temps.n>from){int mode=(int)(intptr_t)memory_temps.v[--memory_temps.n];Var *v=memory_temps.v[--memory_temps.n];if(mode==2)v->shared--;else if(mode==4)v->pinned--;else v->exclusive=false;}
}
/* The saved address of an assignment target only needs its owner to stay
 * alive and unmoved: siblings may still be borrowed mut by the right side. */
static void reserve_address(Var *v,Token *t){
    memory_access(memory_handle(v),t,false,false);v->pinned++;
    push(&memory_temps,v);push(&memory_temps,(void*)(intptr_t)4);
}
static void no_escape(Node *n){
    Var *v=managed_origin(n);
    if(n&&resource_type(n->ty)&&((v&&!v->deferred)||n->ownership))error(n->t,"referência gerenciada não pode escapar; use contrato borrow ou own");
}
static void memory_expr(Node *n);
/* Intermediate aggregates are not whole reads: an unmoved sibling remains usable. */
static Var *memory_reference(Node *n,bool write,bool whole){
    if(!n)return NULL;
    if(n->kind==N_SELF){Var *v=checking->receiver;memory_access(v,n->t,write,whole);n->ownership=v?v->ownership:0;return v;}
    if(n->kind==N_NAME){Var *v=memory_place(n);memory_access(v,n->t,write,whole);n->ownership=v?memory_handle(v)->ownership:0;return v;}
    if(n->kind==N_MEMBER){
        (void)memory_reference(n->a,false,false);Var *v=managed_origin(n);memory_access(v,n->t,write,whole);n->ownership=n->a->ownership==2?2:v?memory_handle(v)->ownership:0;
        if(n->field&&n->field->borrowed)n->ownership=2;
        if(write&&n->ownership==2)error(n->t,"mutação exige acesso exclusivo");return v;
    }
    memory_expr(n);Var *v=managed_origin(n);memory_access(v,n->t,write,whole);return v;
}
static void hold_value(Node *n){Var *v=managed_origin(n);if(resource_type(n->ty)&&v&&!v->deferred)loan_add(v,2,n->t,true);}
static Var *borrow_reference(Node *n,int mode){
    Var *v=memory_reference(n,false,true);
    if(mode==3&&n->ownership==2)error(n->t,"borrow mut incompatível com retorno ou referência compartilhada");
    return v;
}
static void memory_consume(Var *v,Token *t,bool whole){
    if(v&&whole&&v->capture_roots.n)error(t,"closure com captura borrow não pode escapar por move ou retorno; passe borrow");
    if(!v||v->ownership!=1||(memory_handle(v)->ownership!=1&&!(v->parent&&memory_handle(v)->ownership==3))||v->root)error(t,"somente own pode ser movido ou liberado");
    /* A method of a class with drop may take a field of its own `borrow mut
     * self` if it puts a value back before leaving (checked by memory_lent). */
    for(Var *parent=v->parent;parent;parent=parent->parent){Class *c=object(parent->ty)?find_class(parent->ty.name):NULL;if(c&&(c->closure||find_method(c,"drop",NULL))&&!(checking->owner==c&&same(checking->t->text,"drop"))&&!(c->closure==false&&parent==checking->receiver&&parent->ownership==3))error(t,"campo de classe com drop ou captura de closure não pode ser consumido parcialmente");}
    memory_alive(v,t,whole);Var *h=memory_handle(v);
    if(loan_conflict(v,true,true)||loan_pinned(v))error(t,"não é possível mover/liberar proprietário com borrow ativo");
    if(h->loop<memory_loop)error(t,"não é possível consumir proprietário externo dentro de laço");
    v->moved=true;
}
/* Leaving a method of a class with drop: a field moved out of `borrow mut
 * self` must have been put back, or drop would see an empty owner. */
static void memory_lent(Token *t){
    for(int i=0;i<memory_places.n;i++){Var *p=memory_places.v[i];
        if(!p->moved||!p->parent)continue;Var *h=memory_handle(p);
        /* Only classes with drop: other classes keep the release idiom
         * (`own antigo = move(self.campo)`), checked for null at run time. */
        Class *c=object(p->parent->ty)?find_class(p->parent->ty.name):NULL;
        if(h==checking->receiver&&h->ownership==3&&p->parent==h&&c&&find_method(c,"drop",NULL)&&!same(checking->t->text,"drop"))error(t,"campo own movido de borrow mut precisa receber um valor antes de sair da função: %s",p->t->text);}
}
static Node *borrow_capture_initializer;
static void memory_take(Node *n){
    if(slice_type(n->ty))error(n->t,"slice não possui os dados; use borrow com origem viva");
    owned_type(n->ty,n->t);
    if(n->kind==N_BUILTIN&&n->op==T_FILE_OPEN){n->ownership=1;memory_expr(n);return;}
    if(n->kind==N_BUILTIN&&n->op==T_MOVE){
        Node *a=n->items.v[0];Var *v=memory_place(a);
        if(!v)error(n->t,"move exige o nome de own ou campo own");
        if(a->kind==N_MEMBER)(void)memory_reference(a->a,false,false);
        memory_consume(v,n->t,true);n->var=v;n->ownership=1;return;
    }
    if(n->kind==N_CALL&&call_contract(n)->result_mode==1)n->ownership=1;
    memory_expr(n);
    if(n->capture_roots.n&&n!=borrow_capture_initializer)error(n->t,"closure com captura borrow exige vínculo own local; passe borrow");
    if(n->kind!=N_NEW&&n->kind!=N_ARRAY&&!(n->kind==N_BUILTIN&&(n->op==T_BUFFER||n->op==T_TRY_BUFFER||n->op==T_ALLOC))&&!(n->kind==N_CALL&&call_contract(n)->result_mode==1))error(n->t,"own exige alocação nova, retorno own ou move(proprietario)");
    n->ownership=1;
}
static void memory_arguments(Node *n,TypeRef *r){
    for(int i=0;i<n->items.n;i++){
        Node *a=n->items.v[i];int mode=parameter_mode(r,i);
        if(mode==1)memory_take(a);
        else if(mode>=2){
            /* A deduced borrow keeps accepting the unmanaged pointers that
             * legacy callers passed before the mode was inferred. */
            Function *f=n->kind==N_CALL?n->fn:NULL;Var *p=f&&i<f->params.n?f->params.v[i]:NULL;
            Var *v=borrow_reference(a,mode);
            if((!v||v->deferred)&&p&&p->implicit_mode>=2&&!managed_origin(a)){memory_expr(a);no_escape(a);continue;}
            loan_add(v,mode,a->t,true);
        }
        else{memory_expr(a);no_escape(a);}
    }
}
static void memory_expr(Node *n){
    if(n&&n->kind==N_CAST){memory_expr(n->a);n->ownership=n->a->ownership;return;}
    if(n&&n->kind==N_BUILTIN&&n->op==T_UTF8){n->ownership=2;return;}
    if(n&&n->kind==N_BUILTIN&&n->op==T_LEN){
        int old=memory_temps.n;Node *input=n->items.v[0];memory_expr(input);
        if(input->ty.depth&&!input->ownership)error(n->t,"len de buffer exige own/borrow gerenciado");
        loans_end(old);return;
    }
    if(n&&n->kind==N_BUILTIN&&n->op==T_SLICE_MAKE){
        int old=memory_temps.n;Node *input=n->items.v[0];Var *v=memory_reference(input,false,true);
        if(!v||!input->ownership)error(n->t,"fatia exige buffer ou slice gerenciado");
        loan_add(v,2,n->t,true);memory_expr(n->items.v[1]);memory_expr(n->items.v[2]);loans_end(old);n->ownership=input->ownership;return;
    }
    if(!n)return;
    if(n->kind==N_BUILTIN&&n->op==T_FILE_OPEN){if(n->ownership!=1)error(n->t,"file_open exige destino own ou retorno own");memory_expr(n->items.v[0]);hold_value(n->items.v[0]);memory_expr(n->items.v[1]);return;}
    if(n->kind==N_BUILTIN&&(n->op==T_FILE_READ||n->op==T_FILE_WRITE||n->op==T_FILE_CLOSE||n->op==T_FILE_SYNC||n->op==T_ARG_COPY||n->op==T_WRITE_BYTES)){
        int old=memory_temps.n,buffer=(n->op==T_FILE_CLOSE||n->op==T_FILE_SYNC)?-1:1;
        if(n->op==T_ARG_COPY||n->op==T_WRITE_BYTES)memory_expr(n->items.v[0]);
        else{Node *file=n->items.v[0];Var *v=borrow_reference(file,3);loan_add(v,3,n->t,true);}
        if(buffer>=0){Node *b=n->items.v[buffer];Var *v=memory_reference(b,false,true);if(v&&!v->deferred){int mode=(n->op==T_FILE_WRITE||n->op==T_WRITE_BYTES)?2:3;if(mode==3&&b->ownership==2)error(n->t,"IO exige buffer mutável");loan_add(v,mode,n->t,true);}memory_expr(n->items.v[2]);}
        loans_end(old);return;
    }
    if(n->kind==N_NAME||n->kind==N_MEMBER||n->kind==N_SELF){(void)memory_reference(n,false,resource_type(n->ty));return;}
    if(n->kind==N_BUILTIN&&n->op==T_MOVE)error(n->t,"move só pode inicializar own, argumento own ou retorno own");
    Var *origin=managed_origin(n);
    if(origin&&!origin->deferred&&((n->kind==N_UNARY&&(n->op=='&'||n->op=='*'))||(n->kind==N_BINARY&&n->ty.depth)||(n->kind==N_BUILTIN&&(n->op==T_TEXT||n->op==T_BYTES))))error(n->t,"ponteiro gerenciado exige indexação verificada; extração de ponteiro bruto não é permitida");
    if(n->kind==N_CALL){
        int old=memory_temps.n;
        Var *reserved=NULL;int reservation=-1;
        if(!n->fn){if(closure_type(n->a->ty)){Var *v=borrow_reference(n->a,n->a->ty.ref->receiver_mode);loan_add(v,n->a->ty.ref->receiver_mode,n->t,true);}else memory_expr(n->a);}
        if(n->fn&&n->fn->owner){
            Var *v=memory_reference(n->a->a,false,true);
            if(!v&&n->a->a->ownership==1)error(n->t,"resultado own temporário exige vínculo own local antes de chamar métodos");
            if(v&&!v->deferred){
                Collection *c=collection_of(n->a->a->ty);const char *name=n->a->t->text;
                if((!c&&!n->fn->receiver_mode)||(c&&(name[0]=='_'||same(name,"dispose"))))error(n->t,"método não permitido em referência gerenciada");
                bool read=c?(same(name,"get")||same(name,"get_or")||same(name,"contains")||same(name,"has")||same(name,"keys")||same(name,"values")):n->fn->receiver_mode==2;
                if(!read){if(n->a->a->ownership==2)error(n->t,"mutação exige acesso exclusivo");memory_access(v,n->t,true,true);reserved=v;reservation=memory_temps.n;}
                loan_add(v,2,n->t,true);
            }
        }
        TypeRef *r=call_contract(n);memory_arguments(n,r);
        if(reserved){
            reserved->shared--;memmove(memory_temps.v+reservation,memory_temps.v+reservation+2,(size_t)(memory_temps.n-reservation-2)*sizeof(void*));memory_temps.n-=2;
            loan_add(reserved,3,n->t,true);
        }
        loans_end(old);
        /* keys()/values() of the intrinsic collections return own since the
         * iteration gap was closed; legacy callers that keep the result in a
         * plain let and free it by hand stay valid. safe_node rejects the
         * marked node, so checked code still needs an own binding. */
        if(r->result_mode==1&&n->ownership!=1&&n->fn&&n->fn->owner&&collection_of(n->a->a->ty)){n->legacy_own=true;n->ownership=0;return;}
        if(r->result_mode==1&&n->ownership!=1)error(n->t,"referência gerenciada não pode escapar: resultado own exige vínculo own local, transferência ou free explícito");
        n->ownership=r->result_mode;return;
    }
    if(n->kind==N_NEW){
        int old=memory_temps.n;
        if(n->cls->closure){
            for(int i=0;i<n->items.n;i++){Field *f=n->cls->fields.v[i];Node *a=n->items.v[i];
                if(f->owned)memory_take(a);else if(f->borrowed){Var *v=borrow_reference(a,2);loan_add(v,2,a->t,true);push(&n->capture_roots,memory_handle(v));}else{memory_expr(a);no_escape(a);}}
            n->ownership=1;
        }else if(n->cls->value){for(int i=0;i<n->items.n;i++)memory_expr(n->items.v[i]);}
        else if(n->cls->record){
            Vec fields=n->variant?n->variant->fields:n->cls->fields;
            for(int i=0;i<n->items.n;i++){Node *a=n->items.v[i];Field *f=fields.v[i];if(f->owned)memory_take(a);else{memory_expr(a);no_escape(a);}}
            if(has_owned_fields(n->cls))n->ownership=1;
        }else if(n->fn)memory_arguments(n,function_type(n->fn).ref);
        loans_end(old);return;
    }
    if(n->kind==N_INDEX){
        int old=memory_temps.n;Var *v=memory_reference(n->a,false,true);hold_value(n->a);memory_expr(n->b);loans_end(old);
        if(v&&!n->a->ownership)n->a->ownership=memory_handle(v)->ownership;n->ownership=n->a->ownership;return;
    }
    if(n->kind==N_BINARY){memory_expr(n->a);hold_value(n->a);memory_expr(n->b);return;}
    if(n->kind==N_COND){memory_expr(n->a);memory_expr(n->b);memory_expr(n->c);return;}
    if(n->kind==N_BUILTIN&&n->op==T_READ){
        int old=memory_temps.n;Node *a=n->items.v[0];Var *v=memory_reference(a,false,true);
        if(v&&!v->deferred){if(a->ownership==2)error(n->t,"read_bytes exige acesso exclusivo");memory_access(v,n->t,true,true);loan_add(v,3,n->t,true);}
        memory_expr(n->items.v[1]);loans_end(old);return;
    }
    memory_expr(n->a);memory_expr(n->b);
    for(int i=0;i<n->items.n;i++){Node *a=n->items.v[i];memory_expr(a);if(n->kind==N_ARRAY)no_escape(a);else hold_value(a);}
    if(n->kind==N_BUILTIN&&n->op==T_LEN&&((Node*)n->items.v[0])->ty.depth&&!((Node*)n->items.v[0])->ownership)error(n->t,"len de buffer exige own/borrow gerenciado");
}
static bool *memory_snapshot(void){bool *s=mem((size_t)memory_places.n);for(int i=0;i<memory_places.n;i++)s[i]=((Var*)memory_places.v[i])->moved;return s;}
static void memory_restore(bool *s){for(int i=0;i<memory_places.n;i++)((Var*)memory_places.v[i])->moved=s[i];}
/* Borrows end at their last use (alpha.18) for bindings whose mode was inferred
 * (`let r = dono`, `let f = x => ...`, closures passed straight to a borrow
 * parameter): the loan is released after the last statement of the block that
 * mentions the binding, unless a live binding still derives from it. Explicit
 * `borrow x: T = ...` keeps its loan until the end of the block, as before. */
static bool memory_mentions(Node *n,Var *v){
    if(!n)return false;
    if(n->kind==N_NAME&&n->var==v)return true;
    if(memory_mentions(n->a,v)||memory_mentions(n->b,v)||memory_mentions(n->c,v)||memory_mentions(n->step,v))return true;
    for(int i=0;i<n->items.n;i++)if(memory_mentions(n->items.v[i],v))return true;
    return false;
}
static void memory_release(Var *v){
    if(v->loan_released)return;v->loan_released=true;
    Var *at=v->loan?v->loan:v->root;
    if(at){if(v->ownership==2)at->shared--;if(v->ownership==3)at->exclusive=false;}
    for(int j=0;j<v->capture_roots.n;j++)((Var*)v->capture_roots.v[j])->shared--;
}
static void memory_release_unused(Node *block,int next,int scope_start){
    for(int k=memory_scope.n-1;k>=scope_start;k--){
        Var *v=memory_scope.v[k];if(!v->last_use||v->loan_released||(!v->root&&!v->capture_roots.n))continue;
        bool used=false;
        for(int j=next;j<block->items.n&&!used;j++)used=memory_mentions(block->items.v[j],v);
        for(int d=scope_start;d<memory_scope.n&&!used;d++){Var *w=memory_scope.v[d];if(w!=v&&!w->loan_released&&w->root==v)used=true;}
        if(!used)memory_release(v);
    }
}
static int memory_stmt(Node *n){
    int flow=FLOW_NORMAL;
    switch(n->kind){
    case N_UNSAFE:flow=memory_stmt(n->a);break;
    case N_BLOCK:{
        int old=memory_scope.n;
        for(int i=0;i<n->items.n;i++){
            bool *dead=(flow&FLOW_NORMAL)?NULL:memory_snapshot();int f=memory_stmt(n->items.v[i]);
            if(dead){memory_restore(dead);free(dead);}else flow=(flow&~FLOW_NORMAL)|f;
            if(!dead)memory_release_unused(n,i+1,old);
        }
        for(int i=memory_scope.n-1;i>=old;i--)memory_release(memory_scope.v[i]);
        memory_scope.n=old;break;
    }
    case N_LET:{
        Var *v=n->var;v->loop=memory_loop;v->moved=false;v->loan_released=false;
        if(slice_type(v->ty)&&v->ownership<2)error(n->t,"slice exige vínculo borrow");
        if(v->ownership==1){
            Node *previous=borrow_capture_initializer;borrow_capture_initializer=n->a;memory_take(n->a);borrow_capture_initializer=previous;
            v->capture_roots=n->a->capture_roots;for(int i=0;i<v->capture_roots.n;i++)loan_add(v->capture_roots.v[i],2,n->t,false);
        }
        else if(v->ownership>=2){
            Var *source=borrow_reference(n->a,v->ownership);loans_end(0);
            /* for (x in xs) over a legacy (unmanaged) collection: no loan to track. */
            if((!source||!resource_type(v->ty))&&!strncmp(v->t->text,"$items",6)){v->ownership=0;memory_expr(n->a);push(&memory_scope,v);break;}
            if(!source||!resource_type(v->ty))error(n->t,"borrow exige o nome de um own ou borrow gerenciado");
            loan_add(source,v->ownership,n->t,false);v->root=memory_handle(source);v->loan=source;
        }else{memory_expr(n->a);no_escape(n->a);}
        push(&memory_scope,v);break;
    }
    case N_ASSIGN:{
        Var *v=managed_origin(n->a);bool owned_field=n->a->kind==N_MEMBER&&n->a->field->owned;
        /* `dono = new T(...)` on an own local releases the previous value (if it
         * was not moved) and takes the new one: same as an own field. */
        bool owned_local=n->a->kind==N_NAME&&v&&v==n->a->var&&v->ownership==1&&!v->deferred&&!v->root&&!v->parent;
        if(owned_local){
            if(n->op!='=')error(n->t,"own aceita somente atribuição simples");
            if(v->capture_roots.n)error(n->t,"closure com captura borrow não pode ser reatribuída");
            if(loan_conflict(v,true,true)||v->pinned)error(n->t,"mutação exige acesso exclusivo; há borrow ativo");
            if(v->moved&&v->loop<memory_loop)error(n->t,"reinicialize o own movido fora do laço ou antes de movê-lo");
            memory_take(n->b);n->replace_owned=true;v->moved=false;
            for(int i=0;i<memory_places.n;i++){Var *p=memory_places.v[i];if(descendant(p,v))p->moved=false;}
            loans_end(0);break;
        }
        if(owned_field){
            if(!v||!memory_place(n->a))error(n->t,"campo own exige posição em proprietário gerenciado");
            (void)memory_reference(n->a->a,false,false);memory_access(memory_handle(v),n->t,true,false);
            if(loan_conflict(memory_place(n->a),true,true))error(n->t,"mutação de campo own exige acesso exclusivo; há borrow ativo");
            if(n->op!='=')error(n->t,"campo own aceita somente atribuição simples");
        }else{
            memory_expr(n->a);
            if(n->a->ownership==2)error(n->t,"mutação exige acesso exclusivo");
            if(v&&n->a->kind==N_NAME)error(n->t,"referência own/borrow/defer não pode ser reatribuída");
            memory_access(v,n->t,true,false);
        }
        /* Reserve the saved address: reads are permitted while the RHS runs. */
        /* An own field may be moved out by its own right side
         * (`self.a = f(move(self.a))`): pin the object that holds it. */
        Var *pin=owned_field&&memory_place(n->a)?memory_place(n->a)->parent:v;
        int old=memory_temps.n;if(pin&&!pin->deferred)reserve_address(pin,n->t);
        if(owned_field){memory_take(n->b);n->replace_owned=true;v->moved=false;for(int i=0;i<memory_places.n;i++){Var *p=memory_places.v[i];if(descendant(p,v))p->moved=false;}}
        else{memory_expr(n->b);no_escape(n->b);}loans_end(old);break;
    }
    case N_FREE:case N_DEFER:{
        Var *v=managed_origin(n->a);
        if(n->kind==N_DEFER){memory_expr(n->a);if(n->a->kind!=N_NAME||v)error(n->t,"defer free exige variável let ainda não gerenciada");n->a->var->deferred=true;n->var=n->a->var;}
        else if(v){if(v->deferred||!memory_place(n->a))error(n->t,"free exige proprietário original sem defer");memory_consume(v,n->t,false);n->var=v;}
        else if(n->a->kind==N_CALL&&call_contract(n->a)->result_mode==1)memory_take(n->a);
        else memory_expr(n->a);break;
    }
    case N_IF:{
        memory_expr(n->a);loans_end(0);bool *before=memory_snapshot();int yes=memory_stmt(n->b);bool *after=memory_snapshot();memory_restore(before);
        int no=n->c?memory_stmt(n->c):FLOW_NORMAL;
        for(int i=0;i<memory_places.n;i++){Var *v=memory_places.v[i];if(!(no&FLOW_NORMAL))v->moved=(yes&FLOW_NORMAL)?after[i]:before[i];else if(yes&FLOW_NORMAL)v->moved|=after[i];}
        free(before);free(after);flow=yes|no;break;
    }
    case N_MATCH:{
        Var *source=NULL;
        if(n->ownership==1)memory_take(n->a);
        else if(n->ownership==2){source=borrow_reference(n->a,2);if(!source)error(n->t,"match emprestado exige own/borrow vivo; use match(move(dono)) para consumir");}
        else memory_expr(n->a);
        loans_end(0);if(source)loan_add(source,2,n->t,false);
        bool *before=memory_snapshot(),*joined=mem((size_t)memory_places.n);flow=0;bool live=false;
        for(int i=0;i<n->items.n;i++){
            memory_restore(before);Node *arm=n->items.v[i];
            for(int j=0;j<arm->items.n;j++){Var *v=((Node*)arm->items.v[j])->var;v->loop=memory_loop;if(v->ownership==2)v->root=memory_handle(source);}
            int f=memory_stmt(arm->a);flow|=f;
            if(f&FLOW_NORMAL){live=true;for(int j=0;j<memory_places.n;j++)joined[j]|=((Var*)memory_places.v[j])->moved;}
        }
        memory_restore(live?joined:before);if(source)source->shared--;free(before);free(joined);break;
    }
    case N_WHILE:{
        memory_loop++;memory_expr(n->a);loans_end(0);int body=memory_stmt(n->b);if(n->step)memory_stmt(n->step);memory_loop--;
        flow=(body&FLOW_RETURN)|FLOW_NORMAL;break;
    }
    case N_RETURN:
        /* `return dono` of a local own binding moves it: same as return move(dono). */
        if(n->a&&checking->result_mode==1&&n->a->kind==N_NAME&&n->a->var&&n->a->var->ownership==1){
            Node *m=node(N_BUILTIN,n->a->t);m->op=T_MOVE;push(&m->items,n->a);m->ty=n->a->ty;n->a=m;
        }
        if(n->a&&checking->result_mode==1)memory_take(n->a);
        else if(n->a&&checking->result_mode>=2){
            Var *v=borrow_reference(n->a,checking->result_mode);loans_end(0);
            if(checking->result_from==-3){if(!v||!memory_root(v)->static_text)error(n->t,"retorno borrow(static) aceita só dados estáticos: texto literal, b\"...\" ou outra função borrow(static)");loans_end(0);memory_lent(n->t);flow=FLOW_RETURN;break;}
            Var *expected=checking->result_from==-1?checking->receiver:checking->params.v[checking->result_from];
            if(!v||memory_root(v)!=expected)error(n->t,"retorno borrow deve derivar do parâmetro declarado; referência local não pode escapar");
            loan_add(v,checking->result_mode,n->t,true);
        }else{memory_expr(n->a);no_escape(n->a);}loans_end(0);memory_lent(n->t);flow=FLOW_RETURN;break;
    case N_PRINT:for(int i=0;i<n->items.n;i++){Node *a=n->items.v[i];memory_expr(a);hold_value(a);}break;
    case N_EXPR:memory_expr(n->a);no_escape(n->a);break;
    case N_BREAK:flow=FLOW_BREAK;break;
    case N_CONTINUE:flow=FLOW_CONTINUE;break;
    default:break;
    }
    loans_end(0);return flow;
}
static void check_ownership(void){
    for(int i=0;i<classes.n;i++){Class *c=classes.v[i];if(c->closure||(c->tagged&&!c->value))owned_type(class_type(c),c->t);}
    for(int i=0;i<classes.n;i++){Class *c=classes.v[i];instantiation_site=c->site;instantiation_name=c->generic?c->generic->t->text:NULL;for(int j=0;j<c->fields.n;j++){Field *f=c->fields.v[j];if(f->owned)owned_type(f->ty,f->t);}}instantiation_site=NULL;
    for(int i=0;i<all_functions.n;i++){
        checking=all_functions.v[i];memory_scope.n=0;memory_places.n=0;memory_temps.n=0;memory_loop=0;
        instantiation_site=checking->site;instantiation_name=checking->generic?checking->generic->t->text:NULL;
        for(int j=0;j<checking->vars.n;j++)push(&memory_places,checking->vars.v[j]);collect_places(checking->body);
        if(checking->receiver)push(&memory_places,checking->receiver);
        if(checking->result_mode==1)owned_type(checking->result,checking->t);
        for(int j=0;j<checking->params.n;j++){Var *p=checking->params.v[j];if(p->ownership&&(!equal_type(p->ty,type_str)||p->ownership==1))owned_type(p->ty,p->t);}
        if(memory_stmt(checking->body)&FLOW_NORMAL)memory_lent(checking->t);
    }
    instantiation_site=NULL;
}
