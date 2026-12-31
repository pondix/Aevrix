#pragma once
#include "kernel.hpp"
// The CLI uses the same native runtime HTTP/JSON functions as compiled programs.
extern "C" {
void av_init(int,char**);
const char *av_ollama_chat(const char*,const char*,const char*,uint64_t);
const char *av_llm_chat(const char*,const char*,const char*,const char*,uint64_t);
}
namespace av {
inline S ai_env(const char* key){const char* v=std::getenv(key);return v?v:"";}
inline void ai_help(){std::cout<<"aevc ai generate \"instruction\" [-o new-file.aev] [--model MODEL]\n"
  "aevc ai explain SOURCE [--model MODEL]\n"
  "aevc ai fix SOURCE [-o new-file.aev] [--model MODEL]\n"
  "Options: --provider ollama|openai --endpoint URL --timeout-ms N\n"
  "Environment: AEVRIX_AI_PROVIDER, AEVRIX_AI_ENDPOINT, AEVRIX_AI_MODEL, AEVRIX_AI_API_KEY\n"
  "Default provider: local Ollama at http://127.0.0.1:11434/api/chat. Model must be configured.\n"
  "Generate/fix returns a checked single-file draft; explain returns text. No generated code is run.\n";}
inline S ai_context(){
    Lines l={"You are an Aevrix 1.0 coding assistant. Use only its actual syntax and APIs.",
    "General programs may execute top-level statements after optional functions; no main or semicolons needed. fn name(x:u64) -> u64 { ... }; omit -> void for a void function. let immutable, var mutable; types inferred for local variables.",
    "Types: u64 (bare integer literals or u64 suffix), i64 (i64 suffix, checked), f64, bool, str, u64s, f64s, sqlite, stmt. No implicit casts, classes, general exceptions or dynamic lists. Struct declarations: struct Person { name: str, age: u64 }; Person(\"Nick\", 43) constructs; p.name reads; var p allows direct field writes. Generics: fn identity[T](x:T)->T { return x }; identity[u64](42). Dictionaries: dict_u64(), dict_i64(), dict_f64(), dict_bool(), dict_str(); string keys; d[\"key\"] = value; d[\"key\"] reads; get(d,\"key\",default) handles missing keys. try_parse_u64(str) and try_parse_i64(str) return .ok and .value. Pure scalar task declarations: task square(n:u64)->u64 { return n*n }; let job=spawn(square, 42); await(job) joins; try_await(job) returns .ok and .value. Tasks cannot call normal functions, allocate or perform IO.",
    "Use if condition {...} else {...}, while condition {...}, for i in range(end) {...}, range(start,end), or range(start,end,step). Range end exclusive; step is positive u64. Numeric arrays: [1,2,3] or [1.0,2.0], for value in array {...}, checked indexing a[i]. Strings are immutable; concatenate with +. Compound assignment += -= *= /= %= requires a mutable variable or numeric array element and matching types. print supports multiple scalar arguments. input() or input(\"prompt\") reads a bounded line; assert(bool,\"message\") aborts on false. Function calls returning non-void must be assigned, returned or used in an expression.",
    "Native kernel modules are separate: kernel name(a:u64[],b:u64[]) -> u64 { return sum(a*b); }; numeric arrays can map with array result. Do not mix fn and kernel declarations in one file. For this coding request produce one standalone general program, no imports, no extra files.",
    "For code responses output only Aevrix source, no Markdown fences and no prose. Never invent functions. These are all available builtins:"};
    for(auto& [n,s]:builtins)l.push_back(n+"("+join(s.args,",")+") -> "+s.result);append(l,convenience_signatures());
    return join(l,"\n");
}
inline S strip_code(S s){
    auto first=s.find_first_not_of(" \r\n\t");if(first==S::npos)throw Error("model returned empty source");s=s.substr(first);auto last=s.find_last_not_of(" \r\n\t");s.resize(last+1);
    if(s.rfind("```",0)==0){auto begin=s.find('\n'),end=s.rfind("```");require(begin!=S::npos&&end>begin,"model returned incomplete code fence");require(end+3==s.size(),"model returned extra text after code fence");s=s.substr(begin+1,end-begin-1);}return s+"\n";
}
inline int ai_main(int argc,char** argv){
    if(argc<=2||is(S(argv[2]),{"--help","-h"})){ai_help();return 0;}
    S action=argv[2],provider=ai_env("AEVRIX_AI_PROVIDER"),endpoint=ai_env("AEVRIX_AI_ENDPOINT"),model=ai_env("AEVRIX_AI_MODEL"),input;fs::path out;uint64_t ms=120000;
    require(is(action,{"generate","explain","fix"}),"unknown AI action");if(provider.empty())provider="ollama";
    for(int i=3;i<argc;i++){S x=argv[i];auto val=[&](){require(i+1<argc,"missing value for "+x);return S(argv[++i]);};if(x=="--provider")provider=val();else if(x=="--endpoint")endpoint=val();else if(x=="--model")model=val();else if(x=="--timeout-ms"){S t=val();auto r=std::from_chars(t.data(),t.data()+t.size(),ms);require(r.ec==std::errc()&&r.ptr==t.data()+t.size()&&ms>=1&&ms<=300000,"invalid timeout");}else if(is(x,{"-o","--out"}))out=fs::u8path(val());else if(x=="--help"){ai_help();return 0;}else{require(input.empty(),"provide one quoted instruction or source file");input=x;}}
    require(!input.empty()&&!model.empty(),"AI input and model are required; set AEVRIX_AI_MODEL or use --model");require(is(provider,{"ollama","openai"}),"provider must be ollama or openai");if(endpoint.empty()){require(provider=="ollama","set AEVRIX_AI_ENDPOINT to the OpenAI-compatible HTTPS chat endpoint");endpoint="http://127.0.0.1:11434/api/chat";}
    require(action!="explain"||out.empty(),"explain writes to stdout; -o is only for code drafts");
    if(!out.empty()){require(out.extension()==".aev","AI source output must end in .aev");require(!fs::exists(out),"refusing to overwrite an existing file");}
    S context=ai_context(),prompt;
    if(action=="generate")prompt=context+"\n\nTask: "+input;
    else{S code=read(fs::u8path(input),MAX_SOURCE);prompt=context+"\n\n"+(action=="explain"?"Explain this Aevrix source accurately in plain language. No code-only requirement for this action.":"Fix this Aevrix program, preserving its intent. Return only complete source.")+"\nSOURCE:\n"+code;}
    require(prompt.size()<MAX_SOURCE,"AI prompt exceeds 2 MiB limit");av_init(argc,argv);S secret=ai_env("AEVRIX_AI_API_KEY");const char* r=provider=="ollama"?av_ollama_chat(endpoint.c_str(),model.c_str(),prompt.c_str(),ms):av_llm_chat(endpoint.c_str(),secret.c_str(),model.c_str(),prompt.c_str(),ms);
    S response=r;if(action=="explain"){std::cout<<response<<"\n";return 0;}S source=strip_code(response);auto t=lex(source,"AI-draft.aev");
    // Parse and type check without compiling or executing; invalid drafts are returned on stdout for repair.
    try{if(t[0].v=="kernel")generate_kernels(KernelParser(t).parse(),1,false);else {auto g=general_tokens(t,0,true);g.push_back(t.back());auto expanded=specialize_generics(g);General(expanded).generate("");}}catch(const std::exception& e){std::cout<<source;std::cerr<<"AI draft did not pass type checking: "<<e.what()<<"\nNo file was created. Review and repair the draft.\n";return 2;}
    if(out.empty())std::cout<<source;else{require(!fs::exists(out),"refusing to overwrite existing file");{auto f=std::fopen(out.string().c_str(),"wbx");require(f,"cannot create new output file");size_t n=std::fwrite(source.data(),1,source.size(),f);int rc=std::fclose(f);require(n==source.size()&&!rc,"AI draft write failed");}std::cout<<out.string()<<" (type-checked draft; not executed)\n";}return 0;
}
}
