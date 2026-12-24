/* AssisWeb (.aw): a JS-like way to write pages. The tokens of a .aw file
 * are rewritten into the page AssisScript that std/web.assis already
 * accepts, before imports are resolved; nothing after this sees .aw.
 *
 *  - std/web.assis is imported implicitly;
 *  - statements at the top of the file run on Load (they become `main`);
 *  - `function` = `fn`, `===`/`!==` = `==`/`!=`, top-level
 *    `const NAME = 5;` is a global constant (int or bool), other `const`
 *    are `val`;
 *  - `document.x`, `state.x`, `console.x`, `net.x`, `storage.x`, `timers.x` = `ns::x`;
 *  - camelCase API names (requireById, setText...) = the snake_case ones;
 *  - an untyped parameter named event/e/ev/evt is `Event`. */
static bool assisweb_file(const char *path){size_t n=strlen(path);return n>3&&same(path+n-3,".aw");}
static Token *aw_token(Token *at,int kind,const char *text){Token *t=mem(sizeof(*t));*t=*at;t->kind=kind;t->text=copy(text,strlen(text));t->str=NULL;t->len=0;return t;}
static bool aw_is(Token *t,int kind,const char *text){return t->kind==kind&&(!text||(t->text&&same(t->text,text)));}
static const char *const assisweb_api[]={
    "add_number","add_text","body_to","clear_click","find_by_id","get_bool","get_int","get_text","is_checked","is_disabled","is_hidden",
    "log_number","make_text","on_click","prevent_default","require_by_id","set_bool","set_disabled","set_hidden","set_int","set_number",
    "set_text","set_text_from","add_class","remove_class","toggle_class","has_class","get_state","set_state","remove_state","query_all","on_rest","clear_rest",NULL};
static const char *const assisweb_namespaces[]={"document","state","console","net","storage","timers",NULL};
/* camelCase of an API name (requireById), or NULL. */
static const char *assisweb_snake(const char *text){
    for(int i=0;assisweb_api[i];i++){
        const char *s=assisweb_api[i],*p=text;bool upper=false;
        for(;*s&&*p;s++,p++){if(*s=='_'){s++;if(!*s||*p!=toupper((unsigned char)*s))break;upper=true;continue;}if(*s!=*p)break;}
        if(!*s&&!*p&&upper)return assisweb_api[i];
    }
    return NULL;
}
static bool assisweb_namespace(Token *t){if(t->kind!=T_ID)return false;for(int i=0;assisweb_namespaces[i];i++)if(same(t->text,assisweb_namespaces[i]))return true;return false;}
static bool aw_event_name(const char *s){return same(s,"event")||same(s,"e")||same(s,"ev")||same(s,"evt");}
/* Copies `fn name(params) ...{body}` from in[at]; returns the index after it. */
static int assisweb_function(Vec *in,int at,Vec *out){
    Token *head=in->v[at];push(out,head);int i=at+1;
    if(i<in->n&&((Token*)in->v[i])->kind==T_ID)push(out,in->v[i++]);
    if(i>=in->n||((Token*)in->v[i])->kind!='(')error(head,"AssisWeb: esperado ( depois do nome da função");
    push(out,in->v[i++]);
    bool expect_name=true;int depth=0;
    for(;i<in->n;i++){
        Token *t=in->v[i];
        if(depth==0&&t->kind==')'){push(out,t);i++;break;}
        if(t->kind=='('||t->kind=='<')depth++;if(t->kind==')'||t->kind=='>')depth--;
        if(depth==0&&expect_name&&t->kind==T_ID){
            Token *next=i+1<in->n?in->v[i+1]:NULL;push(out,t);expect_name=false;
            if(next&&(next->kind==','||next->kind==')')){
                if(!aw_event_name(t->text))error(t,"AssisWeb: dê um tipo ao parâmetro %s (por exemplo %s: int)",t->text,t->text);
                push(out,aw_token(t,':',":"));push(out,aw_token(t,T_ID,"Event"));
            }
            continue;
        }
        if(depth==0&&t->kind==',')expect_name=true;
        push(out,t);
    }
    int braces=0;
    for(;i<in->n;i++){
        Token *t=in->v[i];push(out,t);
        if(t->kind=='{')braces++;
        else if(t->kind=='}'&&!--braces)return i+1;
        else if(t->kind==';'&&!braces)return i+1; /* extern fn ...; */
    }
    error(head,"AssisWeb: função sem }");
}
static void assisweb_rewrite(Vec *raw){
    if(!raw->n)return;
    Token *first=raw->v[0],*end=raw->v[raw->n-1];
    /* 1. Words and operators. */
    Vec words={0};
    for(int i=0;i<raw->n;i++){
        Token *t=raw->v[i],*next=i+1<raw->n?raw->v[i+1]:NULL;
        if(aw_is(t,T_ID,"function")){push(&words,aw_token(t,T_FN,"fn"));continue;}
        if(aw_is(t,T_ID,"var"))error(t,"AssisWeb: use let (ou const) em vez de var");
        if((t->kind==T_EQ||t->kind==T_NE)&&next&&next->kind=='='&&next->line==t->line&&next->col==t->col+2){push(&words,t);i++;continue;}
        if(t->kind==T_ID){const char *snake=assisweb_snake(t->text);if(snake){push(&words,aw_token(t,T_ID,snake));continue;}}
        if(t->kind=='.'&&i>0&&assisweb_namespace(raw->v[i-1])&&next&&next->kind==T_ID){
            Token *before=i>1?raw->v[i-2]:NULL;
            if(!before||(before->kind!='.'&&before->kind!=':')){push(&words,aw_token(t,':',":"));push(&words,aw_token(t,':',":"));continue;}
        }
        push(&words,t);
    }
    /* 2. Declarations stay; statements at the top become main. */
    Vec decls={0},body={0};Token *main_token=NULL;int depth=0;
    for(int i=0;i<words.n;){
        Token *t=words.v[i];
        if(t==end)break;
        if(depth==0&&t->kind==T_IMPORT){while(i<words.n&&((Token*)words.v[i])->kind!=';')push(&decls,words.v[i++]);if(i<words.n)push(&decls,words.v[i++]);continue;}
        if(depth==0&&(t->kind==T_FN||((t->kind==T_PURE||t->kind==T_PUBLIC)&&i+1<words.n&&((Token*)words.v[i+1])->kind==T_FN))){
            int at=i;while(((Token*)words.v[at])->kind!=T_FN)push(&decls,words.v[at++]);
            Token *name=at+1<words.n?words.v[at+1]:NULL;if(name&&aw_is(name,T_ID,"main"))main_token=name;
            i=assisweb_function(&words,at,&decls);continue;
        }
        if(depth==0&&(t->kind==T_ENUM||t->kind==T_STRUCT||t->kind==T_CLASS)){
            int braces=0;for(;i<words.n;i++){Token *d=words.v[i];push(&decls,d);if(d->kind=='{')braces++;else if(d->kind=='}'&&!--braces){i++;break;}}
            continue;
        }
        if(depth==0&&t->kind==T_CONST&&i+3<words.n&&((Token*)words.v[i+1])->kind==T_ID){
            Token *eq=words.v[i+2],*value=words.v[i+3];
            if(eq->kind==':'){push(&decls,aw_token(t,T_CONST,"const"));i++;while(i<words.n&&((Token*)words.v[i])->kind!=';')push(&decls,words.v[i++]);if(i<words.n)push(&decls,words.v[i++]);continue;}
            bool negative=value->kind=='-'&&i+4<words.n;Token *literal=negative?words.v[i+4]:value;Token *semi=i+(negative?5:4)<words.n?words.v[i+(negative?5:4)]:NULL;
            if(eq->kind=='='&&semi&&semi->kind==';'&&(literal->kind==T_INT||(!negative&&(literal->kind==T_TRUE||literal->kind==T_FALSE)))){
                push(&decls,aw_token(t,T_CONST,"const"));push(&decls,words.v[i+1]);push(&decls,aw_token(eq,':',":"));push(&decls,literal->kind==T_INT?aw_token(eq,T_I64,"int"):aw_token(eq,T_BOOL,"bool"));
                for(int k=i+2;k<=i+(negative?5:4);k++)push(&decls,words.v[k]);
                i+=negative?6:5;continue;
            }
        }
        if(t->kind=='{')depth++;else if(t->kind=='}')depth--;
        push(&body,t);i++;
    }
    /* Any other const is a local value, as in JS. */
    for(int i=0;i<words.n;i++){Token *t=words.v[i];if(t->kind==T_CONST){t->kind=T_VAL;t->text=copy("val",3);}}
    if(main_token&&body.n)error(body.v[0],"AssisWeb: o código no topo do arquivo já roda no carregamento; tire o fn main ou mova este código para ele");
    /* 3. import "std/web.assis"; declarations; fn main() { statements } */
    raw->n=0;
    push(raw,aw_token(first,T_IMPORT,"import"));
    Token *path=aw_token(first,T_STR,"\"std/web.assis\"");path->str=copy("std/web.assis",13);path->len=13;push(raw,path);
    push(raw,aw_token(first,';',";"));
    for(int i=0;i<decls.n;i++)push(raw,decls.v[i]);
    if(!main_token){
        Token *at=body.n?body.v[0]:first;
        push(raw,aw_token(at,T_FN,"fn"));push(raw,aw_token(at,T_ID,"main"));push(raw,aw_token(at,'(',"("));push(raw,aw_token(at,')',")"));push(raw,aw_token(at,'{',"{"));
        for(int i=0;i<body.n;i++)push(raw,body.v[i]);
        push(raw,aw_token(end,'}',"}"));
    }
    push(raw,end);
    free(words.v);free(decls.v);free(body.v);
}
