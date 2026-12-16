#include <setjmp.h>
/* Lexical analysis and source diagnostics. Included by the compiler driver. */
enum {
    T_EOF=256,T_ID,T_INT,T_STR,T_CLASS,T_EXTENDS,T_FN,T_LET,T_I64,T_U8,T_BOOL,T_TEXT,T_VOID,
    T_IF,T_ELSE,T_WHILE,T_RETURN,T_PRINT,T_NEW,T_TRY_NEW,T_FREE,T_SELF,T_TRUE,T_FALSE,T_NULL,
    T_BREAK,T_CONTINUE,T_ALLOC,T_LEN,T_EQ,T_NE,T_LE,T_GE,T_AND,T_OR,T_SHL,T_SHR,
    T_ADDSET,T_SUBSET,T_MULSET,T_DIVSET,T_MODSET,T_ANDSET,T_ORSET,T_XORSET,T_SHLSET,T_SHRSET,T_IMPORT,T_FILE_END,
    T_INC,T_DEC,T_YURI,T_BODY,T_STRUCT,T_BUFFER,T_TRY_BUFFER,T_ASSERT,T_BYTES,T_OWN,T_BORROW,T_MUT,T_MOVE,T_DEFER,T_DIV,T_FOR,T_READ,T_NOW,T_SAFE,T_UNSAFE,
    T_PRIVATE,T_VAL,T_PURE,T_VALUE,T_ENUM,T_MATCH,T_FILE,T_FILE_OPEN,T_FILE_READ,T_FILE_WRITE,T_FILE_CLOSE,T_IO_ERROR,T_ARGC,T_ARG_LEN,T_ARG_COPY,T_NUMTYPE,T_REAL,T_NAMESPACE,T_PUBLIC,T_SLEEP,T_CIVIL,T_FILE_SYNC,T_FILE_REPLACE,T_FILE_REMOVE,T_WRITE_BYTES,T_SLICE,T_SLICE_MAKE,T_EXTERN,T_C_CALLBACK,T_PLATFORM,T_CLOSURE,T_CHAR,T_CONST,T_SUPER,T_WRITE,T_UTF8,T_IS,T_AS,T_ARROW,T_LAMBDA,T_DOTDOT,T_INTERP,T_GROW,T_ADDRESS_OF
};
typedef struct { const char *name; int kind; } Word;
static const Word words[]={
    {"extern",T_EXTERN},{"c_callback",T_C_CALLBACK},{"platform",T_PLATFORM},{"closure",T_CLOSURE},
    {"is",T_IS},{"as",T_AS},{"const",T_CONST},{"super",T_SUPER},{"utf8",T_UTF8},{"address_of",T_ADDRESS_OF},{"fn",T_FN},{"class",T_CLASS},{"import",T_IMPORT},
    {"slice_of",T_SLICE_MAKE},{"read_bytes",T_READ},{"monotonic_ms",T_NOW},{"write_bytes",T_WRITE_BYTES},{"sleep_ms",T_SLEEP},{"civil_ms",T_CIVIL},{"file_sync",T_FILE_SYNC},{"file_replace",T_FILE_REPLACE},{"file_remove",T_FILE_REMOVE},{"File",T_FILE},{"file_open",T_FILE_OPEN},{"file_read",T_FILE_READ},{"file_write",T_FILE_WRITE},{"file_close",T_FILE_CLOSE},{"io_error",T_IO_ERROR},{"arg_count",T_ARGC},{"arg_size",T_ARG_LEN},{"arg_copy",T_ARG_COPY},
    {"slice",T_SLICE},
    {"let",T_LET},{"int",T_I64},{"byte",T_U8},{"bool",T_BOOL},{"text",T_TEXT},{"void",T_VOID},
    {"if",T_IF},{"else",T_ELSE},{"while",T_WHILE},{"return",T_RETURN},{"print",T_PRINT},
    {"new",T_NEW},{"try_new",T_TRY_NEW},{"free",T_FREE},{"self",T_SELF},{"true",T_TRUE},{"false",T_FALSE},{"null",T_NULL},
    {"break",T_BREAK},{"continue",T_CONTINUE},{"alloc",T_BUFFER},{"try_alloc",T_TRY_BUFFER},{"__assis_grow",T_GROW},{"len",T_LEN},{"extends",T_EXTENDS},
    {"struct",T_STRUCT},{"assert",T_ASSERT},{"bytes",T_BYTES},
    {"own",T_OWN},{"borrow",T_BORROW},{"mut",T_MUT},{"move",T_MOVE},{"safe",T_SAFE},{"unsafe",T_UNSAFE},
    {"defer",T_DEFER},{"for",T_FOR},
    {"private",T_PRIVATE},{"val",T_VAL},{"pure",T_PURE},{"enum",T_ENUM},{"match",T_MATCH},{"namespace",T_NAMESPACE},{"public",T_PUBLIC},
    {"i8",T_NUMTYPE},{"i16",T_NUMTYPE},{"i32",T_NUMTYPE},{"i64",T_I64},{"u8",T_U8},{"u16",T_NUMTYPE},{"u32",T_NUMTYPE},{"u64",T_NUMTYPE},{"f32",T_NUMTYPE},{"f64",T_NUMTYPE},


    {NULL,0}
};
typedef struct Token { int kind,line,col; char *text,*str; size_t len; uint64_t number; const char *at; SourceFile *file; } Token;
static Token *instantiation_site;
static const char *instantiation_name;
static Vec tokens; static char *source;
static int cursor=0, parse_depth=0;

/* Diagnostic categories. A001 remains the generic code; the others let the
 * editor group errors and link docs/ERROS.md#codigos. Order matters: safe
 * messages often mention own/borrow, so they are classified before ownership. */
static bool diagnostic_has(const char *message,const char *const *words){
    for(;*words;words++)if(strstr(message,*words))return true;
    return false;
}
static const char *diagnostic_code(const char *message){
    static const char *const syntax[]={"caractere inesperado","no topo use","aninhad","literal de texto não terminad","comentário não terminad","interpolação",NULL};
    static const char *const safety[]={"safe","pure","unsafe","efeito",NULL};
    static const char *const ownership[]={"borrow","own ","own,","own)","empréstimo","emprestad","movid","liberad","exclusiv","escapar","captura","proprietário",NULL};
    static const char *const names[]={"desconhecid","não declarad","inexistente","módulo não encontrado","importação","duplicad","privad","alias de pacote",NULL};
    static const char *const types[]={"imutável","tipo","incompatível","não é possível usar","argumento","exige","recebe","implementa","trait","como em",NULL};
    if((strncmp(message,"esperad",7)==0&&strstr(message,"encontrad"))||diagnostic_has(message,syntax))return "A100";
    if(diagnostic_has(message,safety))return "A300";
    if(diagnostic_has(message,ownership))return "A400";
    if(diagnostic_has(message,names))return "A200";
    if(diagnostic_has(message,types))return "A500";
    return "A001";
}
static const char *diagnostic_hint(const char *message){
    const char *code=diagnostic_code(message);
    if(strstr(message,"módulo não encontrado"))return "Confira o caminho relativo ao arquivo importador e as bibliotecas instaladas. Use -I pasta para bibliotecas externas.";
    if(strstr(message,"texto montado"))return "Declare antes: val texto = \"...${x}...\"; e use texto na condição. Assim o texto é montado uma vez, na ordem certa.";
    if(strstr(message,"interpolação"))return "Cada ${ precisa de um } na mesma linha, com uma expressão dentro: \"total: ${n}\". Para escrever ${ literal use \\${.";
    if(strstr(message,"não declarada")||strstr(message,"desconhecida"))return "Confira a grafia e importe a biblioteca com import \"std/nome.assis\";. Declare variáveis antes do uso.";
    if(message[0]=='?')return "O ? entrega o valor de Ok (ou Some) e devolve o Err (ou None) cedo. A função precisa devolver Result (ou Option) com o mesmo tipo de erro. Veja docs/guia/09-erros.md.";
    if(strncmp(message,"defer",5)==0)return "defer roda a instrução ao sair do bloco: no fim, em return, break ou continue. Ela não pode declarar variáveis nem sair do bloco.";
    if(strstr(message,"match")&&(strstr(message,"literal")||strstr(message,"intervalo")||strstr(message,"repetido")||strstr(message,"braço _")))return "Braços de match aceitam valores (1, 'a', \"texto\", true), listas (1, 2, 3) e intervalos (1..10, o fim não entra). Use _ por último para os demais valores.";
    if(strstr(message,"if usado como valor")||strstr(message,"lados do if")||strstr(message,"if como valor"))return "if como valor: val x = if (condição) a else b; os dois lados têm o mesmo tipo (número, bool ou text).";
    if(strcmp(code,"A100")==0){
        if(strstr(message,"esperado ;"))return "Termine a instrução anterior com ponto e vírgula (;).";
        if(strstr(message,"esperado }"))return "Confira se cada { tem o } correspondente.";
        if(strstr(message,"no topo"))return "Fora de funções só entram declarações: fn, class, struct, enum, const, import e namespace.";
        return "Confira a sintaxe perto do ponto indicado: parênteses, chaves, vírgulas e ponto e vírgula. Veja docs/guia/REFERENCIA-RAPIDA.md.";
    }
    if(strcmp(code,"A300")==0){
        if(strstr(message,"text"))return "Em código safe, text ainda não entra em assinaturas, campos nem coleções. Use String (texto com dono, sem import) ou slice<byte> em parâmetros, ou isole o trecho em unsafe { ... }.";
        return "Código safe só chama funções safe ou pure. Corrija a causa indicada, isole a chamada em unsafe { ... } ou declare a função como unsafe fn.";
    }
    if(strcmp(code,"A400")==0){
        if(strstr(message,"movido")||strstr(message,"liberado"))return "Use o novo proprietário após move; não reutilize um recurso consumido.";
        if(strstr(message,"escapar"))return "Uma referência emprestada não pode sair da função. Declare o parâmetro como borrow (ou mut) ou passe a posse com move(...).";
        return "Encerre o empréstimo anterior em um bloco antes de mutar, mover ou liberar o proprietário.";
    }
    if(strcmp(code,"A200")==0){
        if(strstr(message,"privad"))return "Membros private só podem ser usados dentro da própria classe; exponha um método.";
        if(strstr(message,"duplicad"))return "Cada nome só pode ser declarado uma vez no mesmo escopo; renomeie um deles.";
        if(strstr(message,"método inexistente")||strstr(message,"campo inexistente"))return "Confira o nome do membro e o tipo do objeto. A lista de métodos está em docs/COLECOES.md e nas páginas BIBLIOTECA-*.md.";
        return "Confira a grafia e se a declaração está visível (import, namespace ou public).";
    }
    if(strstr(message,"trait")||strstr(message,"implementa"))return "Um trait lista métodos; cada class em implements escreve todos (exceto os que têm corpo padrão) com os mesmos parâmetros e retorno. Veja docs/guia/12-traits.md.";
    if(strstr(message,"imutável"))return "val, const e a variável de for (x in ...) não mudam depois de criados. Use let para um valor que precisa ser reatribuído.";
    if(strstr(message,"argumentos"))return "Compare a chamada com a assinatura: quantidade, ordem e tipos dos parâmetros devem coincidir.";
    if(strstr(message,"retornam"))return "Retorne um valor do tipo declarado em todos os caminhos da função.";
    if(strstr(message,"índice"))return "Use um índice inteiro entre zero e len(colecao) - 1. Verifique o tamanho antes do acesso.";
    if(strcmp(code,"A500")==0)return "Confira os tipos na declaração e na assinatura da função. Conversões int(...), byte(...), f64(...) e bool(...) devem ser explícitas.";
    return "Confira o trecho indicado e consulte o manual offline e a documentação da biblioteca no VS Code.";
}

/* Inference probes (inferred safe/pure) run the regular checkers and catch the
 * first diagnostic instead of exiting. */
static jmp_buf *probe_jump;static Token *probe_token;static char probe_message[512];
static _Noreturn void error(Token *t,const char *fmt,...) {
    if(probe_jump){va_list pa;va_start(pa,fmt);vsnprintf(probe_message,sizeof(probe_message),fmt,pa);va_end(pa);probe_token=t;longjmp(*probe_jump,1);}
    char message[4096];va_list ap;va_start(ap,fmt);vsnprintf(message,sizeof(message),fmt,ap);va_end(ap);
    if(instantiation_site){size_t used=strlen(message);snprintf(message+used,sizeof(message)-used," [instância de %s em %s:%d]",instantiation_name,instantiation_site->file->path,instantiation_site->line);}
    SourceFile *file=t&&t->file?t->file:current_source;
    const char *base=file?file->text:source,*path=file?file->path:filename;
    const char *a=t&&t->at?t->at:base;const char *start=a;
    while(start>base&&start[-1]!='\n')start--;
    /* Editor columns are UTF-16 code units, as required by VS Code/LSP. */
    int column=1;for(const unsigned char *p=(const unsigned char*)start;p<(const unsigned char*)a;p++)
        if((*p&0xc0)!=0x80)column+=*p>=0xf0?2:1;
    int width=1;if(t&&t->text&&t->kind!=T_STR&&t->kind!=T_EOF){width=0;for(const unsigned char *p=(const unsigned char*)t->text;*p;p++)if((*p&0xc0)!=0x80)width+=*p>=0xf0?2:1;if(!width)width=1;}
    const char *hint=diagnostic_hint(message),*code=diagnostic_code(message);
    if(json_diagnostics){
        fputs("{\"file\":",stderr);json_string(stderr,path?path:"");
        fprintf(stderr,",\"line\":%d,\"column\":%d,\"code\":\"%s\",\"message\":",t?t->line:1,column,code);
        json_string(stderr,message);fprintf(stderr,",\"endColumn\":%d,\"severity\":\"error\",\"hint\":",column+width);json_string(stderr,hint);fputs("}\n",stderr);exit(1);
    }
    fprintf(stderr,"%s:%d:%d: %s: %s\n",path?path:"",t?t->line:1,column,code,message);
    const char *end=a;while(*end&&*end!='\n'&&*end!='\r')end++;
    fputs("  ",stderr);fwrite(start,1,(size_t)(end-start),stderr);fputs("\n  ",stderr);
    for(const char *p=start;p<a;p++) fputc(*p=='\t'?'\t':' ',stderr);
    fputs("^\n",stderr);fprintf(stderr,"  Ajuda: %s\n",hint);exit(1);
}
static bool ascii_alpha(unsigned char c) { return (c>='a'&&c<='z')||(c>='A'&&c<='Z'); }
static bool ascii_digit(unsigned char c) { return c>='0'&&c<='9'; }
static int digit(unsigned char c) {
    if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10; return -1;
}
/* "a ${x} b" becomes T_INTERP ( "a " , x , " b" ): the parser builds one
 * interpolation node and the checker lowers it to String pushes. Nested lexing
 * stops at the `}` that closes the `${`. `\$` writes a literal dollar sign. */
static Token *lex_token(Token *origin,int kind,const char *text){Token *t=mem(sizeof(*t));*t=*origin;t->kind=kind;t->text=(char*)text;t->str=NULL;t->len=0;return t;}
static void lex_tokens(char **pp,int *line_io,int *col_io,bool nested);
static void lex(void){char *p=source;int line=1,col=1;lex_tokens(&p,&line,&col,false);
    Token *t=mem(sizeof(*t));t->kind=T_EOF;t->text="fim do arquivo";t->line=line;t->col=col;t->at=p;t->file=current_source;push(&tokens,t);}
static int lex_nesting;
static void lex_tokens(char **pp,int *line_io,int *col_io,bool nested) {
    char *p=*pp;int line=*line_io,col=*col_io,braces=0;
    while(*p) {
        if(nested&&*p=='}'&&!braces){p++;col++;*pp=p;*line_io=line;*col_io=col;return;}
        if(nested&&*p=='{')braces++;
        if(nested&&*p=='}')braces--;
        if(isspace((unsigned char)*p)){if(*p=='\n'){line++;col=1;}else col++;p++;continue;}
        if((p[0]=='/'&&p[1]=='/')){while(*p&&*p!='\n'){p++;col++;}continue;}
        Token *t=mem(sizeof(*t));t->line=line;t->col=col;t->at=p;t->file=current_source;
        if(p[0]=='/'&&p[1]=='*') {
            int depth=1;p+=2;col+=2;
            while(*p&&depth) {
                if(p[0]=='/'&&p[1]=='*'){depth++;p+=2;col+=2;}
                else if(p[0]=='*'&&p[1]=='/'){depth--;p+=2;col+=2;}
                else {if(*p=='\n'){line++;col=1;}else col++;p++;}
            }
            if(depth)error(t,"comentário de bloco sem fechamento */");free(t);continue;
        }
        if(ascii_alpha((unsigned char)*p)||*p=='_') {
            char *begin=p;while(ascii_alpha((unsigned char)*p)||ascii_digit((unsigned char)*p)||*p=='_'){p++;col++;}
            t->text=copy(begin,(size_t)(p-begin));t->kind=T_ID;
            for(int i=0;words[i].name;i++)if(same(words[i].name,t->text)){t->kind=words[i].kind;break;}
            if((t->kind==T_ID||t->kind==T_GROW)&&!strncmp(t->text,"__assis_",8)&&!current_source->internal)error(t,"o prefixo __assis_ é reservado ao compilador");
            /* b"..." is a byte literal: `\xHH` writes the byte HH itself (not the
             * code point), there is no interpolation, and the value is a static
             * slice<byte> exactly like utf8("..."). Adjacent byte literals join. */
            if(same(t->text,"b")&&*p=='"'){
                p++;col++;size_t cap=64,n=0;unsigned char *str=mem(cap);
                while(*p&&*p!='"'){
                    if(*p=='\n'||*p=='\r')error(t,"literal de bytes sem fechamento; use \\n");
                    unsigned char c=(unsigned char)*p++;col++;
                    if(c=='\\'){
                        if(!*p)error(t,"escape incompleto");c=(unsigned char)*p++;col++;
                        if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';else if(c=='0')c=0;
                        else if(c=='"'||c=='\\'||c=='\'')(void)0;
                        else if(c=='x'){unsigned v=0;for(int i=0;i<2;i++){if(!*p||digit((unsigned char)*p)<0)error(t,"escape de byte exige dois dígitos hexadecimais: \\xHH");v=v*16+(unsigned)digit((unsigned char)*p++);col++;}c=(unsigned char)v;}
                        else if(c=='u')error(t,"literal de bytes não aceita \\u; use \\xHH para cada byte ou um texto UTF-8 comum");
                        else error(t,"escape desconhecido em literal de bytes");
                    }
                    if(n+2>cap){cap*=2;str=realloc(str,cap);if(!str)fatal("memória insuficiente");}
                    str[n++]=c;
                }
                if(*p!='"')error(t,"literal de bytes sem aspas de fechamento");p++;col++;str[n]=0;
                char *text=copy(begin,(size_t)(p-begin));
                if(tokens.n>=4){Token *a=tokens.v[tokens.n-4],*b=tokens.v[tokens.n-3],*lit=tokens.v[tokens.n-2],*c=tokens.v[tokens.n-1];
                    if(a->kind==T_UTF8&&b->kind=='('&&lit->kind==T_STR&&lit->text[0]=='b'&&c->kind==')'){
                        char *joined=mem(lit->len+n+1);memcpy(joined,lit->str,lit->len);memcpy(joined+lit->len,str,n);lit->str=joined;lit->len+=n;
                        size_t la=strlen(lit->text),lb=strlen(text);char *both=mem(la+lb+2);memcpy(both,lit->text,la);both[la]=' ';memcpy(both+la+1,text,lb+1);lit->text=both;free(t);continue;}}
                t->kind=T_UTF8;t->text=copy("utf8",4);push(&tokens,t);push(&tokens,lex_token(t,'(',"("));
                Token *lit=lex_token(t,T_STR,text);lit->str=(char*)str;lit->len=n;push(&tokens,lit);push(&tokens,lex_token(t,')',")"));continue;
            }
        } else if(ascii_digit((unsigned char)*p)) {
            char *begin=p;char *q=p;
            while(ascii_digit((unsigned char)*q)||*q=='_')q++;
            bool real=(*q=='.'&&ascii_digit((unsigned char)q[1]))||*q=='e'||*q=='E';
            if(real&&!(p[0]=='0'&&(p[1]=='x'||p[1]=='X'||p[1]=='b'||p[1]=='B'))){
                if(*q=='.'){q++;while(ascii_digit((unsigned char)*q)||*q=='_')q++;}
                if(*q=='e'||*q=='E'){q++;if(*q=='+'||*q=='-')q++;char *exponent=q;while(ascii_digit((unsigned char)*q)||*q=='_')q++;if(q==exponent)error(t,"expoente real incompleto");}
                char *decimal=mem((size_t)(q-begin)+1);size_t used=0;
                for(char *c=begin;c<q;c++){if(*c=='_'){if(c==begin||!ascii_digit((unsigned char)c[-1])||!ascii_digit((unsigned char)c[1]))error(t,"separador real inválido");}else decimal[used++]=*c;}
                char *end;double value=strtod(decimal,&end);if(*end||!isfinite(value))error(t,"literal real inválido ou infinito; use conversão explícita");
                memcpy(&t->number,&value,8);t->kind=T_REAL;t->text=copy(begin,(size_t)(q-begin));col+=(int)(q-p);p=q;push(&tokens,t);continue;
            }
            while(ascii_alpha((unsigned char)*p)||ascii_digit((unsigned char)*p)||*p=='_'){p++;col++;}
            t->text=copy(begin,(size_t)(p-begin));t->kind=T_INT;
            const char *s=t->text;int base=10;
            if(s[0]=='0'&&(s[1]=='x'||s[1]=='X')){base=16;s+=2;}
            else if(s[0]=='0'&&(s[1]=='b'||s[1]=='B')){base=2;s+=2;}
            bool got=false,sep=false;
            for(;*s;s++) {
                if(*s=='_'){if(!got||sep)error(t,"literal inteiro inválido");sep=true;continue;}
                int d=digit((unsigned char)*s);if(d<0||d>=base)error(t,"literal inteiro inválido");
                if(t->number>(UINT64_MAX-(uint64_t)d)/(uint64_t)base)error(t,"literal excede 64 bits");
                t->number=t->number*(uint64_t)base+(uint64_t)d;got=true;sep=false;
            }
            if(!got||sep)error(t,"literal inteiro inválido");
        } else if(*p=='\'') {
            char *begin=p++;col++;unsigned value=(unsigned char)*p;
            if(!*p||*p=='\''||*p=='\n'||*p=='\r')error(t,"literal de caractere exige exatamente um byte");
            p++;col++;
            if(value=='\\'){
                unsigned char c=(unsigned char)*p++;col++;
                if(c=='n')value='\n';else if(c=='r')value='\r';else if(c=='t')value='\t';else if(c=='0')value=0;
                else if(c=='\\'||c=='\''||c=='"')value=c;
                else if(c=='x'){value=0;for(int i=0;i<2;i++){if(!*p||digit((unsigned char)*p)<0)error(t,"escape de byte exige dois dígitos hexadecimais");value=value*16+(unsigned)digit((unsigned char)*p++);col++;}}
                else error(t,"escape de caractere desconhecido");
            }
            if(*p!='\'')error(t,"literal de caractere exige exatamente um byte; use texto UTF-8 para Unicode");p++;col++;
            t->kind=T_CHAR;t->number=value;t->text=copy(begin,(size_t)(p-begin));
        } else if(*p=='"') {
            char *begin=p++;col++;size_t cap=64,n=0;char *str=mem(cap);bool interpolated=false;int parts=0;Token *piece=t;
            while(*p&&*p!='"') {
                if((*p=='\n'||*p=='\r')&&lex_nesting)error(t,"interpolação ${ sem } de fechamento antes do fim da linha");
                if(*p=='\n'||*p=='\r')error(t,"texto sem fechamento; use \\n");
                if(p[0]=='$'&&p[1]=='{'){
                    if(!interpolated){interpolated=true;push(&tokens,lex_token(t,T_INTERP,copy(begin,1)));push(&tokens,lex_token(t,'(',"("));}
                    if(n){Token *lit=lex_token(piece,T_STR,NULL);str[n]=0;lit->str=str;lit->len=n;lit->text=copy("\"\"",2);if(parts++)push(&tokens,lex_token(t,',',","));push(&tokens,lit);str=mem(cap=64);n=0;}
                    p+=2;col+=2;if(parts++)push(&tokens,lex_token(t,',',","));
                    int before=tokens.n;lex_nesting++;lex_tokens(&p,&line,&col,true);lex_nesting--;
                    if(tokens.n==before)error(t,"interpolação ${} vazia");
                    piece=mem(sizeof(*piece));*piece=*t;piece->line=line;piece->col=col;piece->at=p;continue;
                }
                unsigned char c=(unsigned char)*p++;col++;
                unsigned char bytes[4];int count=1;bytes[0]=c;
                if(c=='\\') {
                    if(!*p)error(t,"escape incompleto");c=(unsigned char)*p++;col++;
                    if(c=='n')bytes[0]='\n';else if(c=='r')bytes[0]='\r';else if(c=='t')bytes[0]='\t';
                    else if(c=='0')bytes[0]=0;else if(c=='"'||c=='\\'||c=='$')bytes[0]=c;
                    else if(c=='x'||c=='u') {
                        int len=c=='x'?2:4;unsigned cp=0;
                        for(int i=0;i<len;i++){if(!*p||digit((unsigned char)*p)<0)error(t,"escape hexadecimal inválido");cp=cp*16+(unsigned)digit((unsigned char)*p++);col++;}
                        if(cp>=0xd800&&cp<=0xdfff)error(t,"surrogate Unicode isolado");
                        if(cp<0x80)bytes[0]=(unsigned char)cp;
                        else if(cp<0x800){count=2;bytes[0]=(unsigned char)(0xc0|(cp>>6));bytes[1]=(unsigned char)(0x80|(cp&63));}
                        else {count=3;bytes[0]=(unsigned char)(0xe0|(cp>>12));bytes[1]=(unsigned char)(0x80|((cp>>6)&63));bytes[2]=(unsigned char)(0x80|(cp&63));}
                    } else error(t,"escape desconhecido");
                }
                if(n+(size_t)count+1>cap){cap*=2;str=realloc(str,cap);if(!str)fatal("memória insuficiente");}
                for(int i=0;i<count;i++)str[n++]=(char)bytes[i];
            }
            if(*p!='"'&&lex_nesting)error(t,"interpolação ${ sem } de fechamento antes do fim da linha");
            if(*p!='"')error(t,"texto sem aspas de fechamento");p++;col++;str[n]=0;
            if(interpolated){
                if(n){Token *lit=lex_token(piece,T_STR,NULL);lit->str=str;lit->len=n;lit->text=copy("\"\"",2);if(parts++)push(&tokens,lex_token(t,',',","));push(&tokens,lit);}
                t->kind=')';t->text=copy(")",1);push(&tokens,t);continue;
            }
            t->kind=T_STR;t->str=str;t->len=n;t->text=copy(begin,(size_t)(p-begin));
            /* "a" "b" (also across lines) is one literal: long texts can be split
             * without runtime concatenation. Interpolated texts do not join. */
            if(tokens.n){Token *prev=tokens.v[tokens.n-1];
                if(prev->kind==T_STR&&prev->text&&prev->text[0]=='"'){
                    char *joined=mem(prev->len+n+1);memcpy(joined,prev->str,prev->len);memcpy(joined+prev->len,str,n);prev->str=joined;prev->len+=n;
                    size_t la=strlen(prev->text),lb=strlen(t->text);char *both=mem(la+lb+2);memcpy(both,prev->text,la);both[la]=' ';memcpy(both+la+1,t->text,lb+1);prev->text=both;free(str);free(t);continue;}}
        } else {
            static const Word ops[]={{"<<=",T_SHLSET},{"..",T_DOTDOT},{">>=",T_SHRSET},{"++",T_INC},{"--",T_DEC},{"==",T_EQ},{"=>",T_ARROW},{"!=",T_NE},{"<=",T_LE},{">=",T_GE},{"&&",T_AND},{"||",T_OR},{"<<",T_SHL},{">>",T_SHR},{"+=",T_ADDSET},{"-=",T_SUBSET},{"*=",T_MULSET},{"/=",T_DIVSET},{"%=",T_MODSET},{"&=",T_ANDSET},{"|=",T_ORSET},{"^=",T_XORSET},{NULL,0}};
            int length=1;t->kind=(unsigned char)*p;
            for(int i=0;ops[i].name;i++){size_t len=strlen(ops[i].name);if(!strncmp(p,ops[i].name,len)){t->kind=ops[i].kind;length=(int)len;break;}}
            if(length==1&&!strchr("{}()[];:,.+-*/%&|^~!<>=?",*p))error(t,"caractere inesperado: 0x%02x",(unsigned char)*p);
            t->text=copy(p,(size_t)length);p+=length;col+=length;
        }
        push(&tokens,t);
    }
    if(nested){Token *t=mem(sizeof(*t));t->line=line;t->col=col;t->at=p;t->file=current_source;t->text="fim do arquivo";error(t,"interpolação ${ sem } de fechamento");}
    *pp=p;*line_io=line;*col_io=col;
}

