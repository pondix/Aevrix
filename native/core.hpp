#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
namespace av {
namespace fs=std::filesystem;
using S=std::string; using Lines=std::vector<S>;
struct Error : std::runtime_error {using runtime_error::runtime_error;};
inline void require(bool b,const S& s){if(!b)throw Error(s);}
template<class T> bool one(const T& x,std::initializer_list<T> ys){return std::find(ys.begin(),ys.end(),x)!=ys.end();}
inline bool is(const S& x,std::initializer_list<S> ys){return one(x,ys);}
inline S num(size_t n){return std::to_string(n);}
inline S join(const Lines& x,const S& sep){S s;for(size_t i=0;i<x.size();++i){if(i)s+=sep;s+=x[i];}return s;}
inline void append(Lines& a,const Lines& b){a.insert(a.end(),b.begin(),b.end());}
inline Lines indent(const Lines& a){Lines b;for(auto& x:a)b.push_back("    "+x);return b;}
inline bool digit(char c){return c>='0'&&c<='9';}
inline bool alpha(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
inline bool ident(const S& s){return !s.empty()&&alpha(s[0])&&std::all_of(s.begin()+1,s.end(),[](char c){return alpha(c)||digit(c);});}
inline bool utf8(const S& s){
    for(size_t i=0;i<s.size();){unsigned c=(unsigned char)s[i++];if(c<0x80)continue;unsigned n,v,min;
        if(c>=0xc2&&c<=0xdf){n=1;v=c&31;min=0x80;}else if(c>=0xe0&&c<=0xef){n=2;v=c&15;min=0x800;}else if(c>=0xf0&&c<=0xf4){n=3;v=c&7;min=0x10000;}else return false;
        if(i+n>s.size())return false;for(unsigned j=0;j<n;++j){unsigned d=(unsigned char)s[i++];if((d&0xc0)!=0x80)return false;v=(v<<6)|(d&63);}if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return false;
    }return true;
}
inline void utf8push(S& s,unsigned x){
    require(x<=0x10ffff&&!(x>=0xd800&&x<=0xdfff),"invalid Unicode scalar");
    if(x<128)s+=(char)x;else if(x<2048){s+=(char)(0xc0|(x>>6));s+=(char)(0x80|(x&63));}
    else if(x<65536){s+=(char)(0xe0|(x>>12));s+=(char)(0x80|((x>>6)&63));s+=(char)(0x80|(x&63));}
    else{s+=(char)(0xf0|(x>>18));s+=(char)(0x80|((x>>12)&63));s+=(char)(0x80|((x>>6)&63));s+=(char)(0x80|(x&63));}
}
inline S decode(const S& s){
    require(s.size()>=2&&s.front()=='"'&&s.back()=='"',"invalid string literal");S r;size_t i=1;
    auto hex4=[&](){unsigned v=0;require(i+4<=s.size()-1,"incomplete Unicode escape");for(int k=0;k<4;k++){char d=s[i++];int x=digit(d)?d-'0':d>='a'&&d<='f'?d-'a'+10:d>='A'&&d<='F'?d-'A'+10:-1;require(x>=0,"invalid Unicode escape");v=(v<<4)|unsigned(x);}return v;};
    while(i<s.size()-1){char c=s[i++];if(c!='\\'){require((unsigned char)c>=32,"control character in string");r+=c;continue;}
      require(i<s.size()-1,"incomplete escape");c=s[i++];switch(c){
      case '"':case '\\':case '/':r+=c;break;case 'b':r+='\b';break;case 'f':r+='\f';break;case 'n':r+='\n';break;case 'r':r+='\r';break;case 't':r+='\t';break;
      case 'u':{unsigned x=hex4();if(x>=0xd800&&x<=0xdbff){require(i+2<s.size()&&s[i]=='\\'&&s[i+1]=='u',"unpaired surrogate");i+=2;unsigned y=hex4();require(y>=0xdc00&&y<=0xdfff,"unpaired surrogate");x=0x10000+((x-0xd800)<<10)+(y-0xdc00);}utf8push(r,x);break;}default:throw Error("invalid string escape");}}
    require(r.find('\0')==S::npos&&utf8(r),"invalid NUL or UTF-8 string");return r;
}
inline S cstr(const S& s){S r="\"";for(unsigned char c:s){r+='\\';r+=(char)('0'+((c>>6)&7));r+=(char)('0'+((c>>3)&7));r+=(char)('0'+(c&7));}return r+"\"";}
inline S literal(const S& s,S& ty){
    S digits=s;bool signed_=false,explicit_=false;
    if(s.size()>3&&is(s.substr(s.size()-3),{"i64","u64"})){
        signed_=s.substr(s.size()-3)=="i64";explicit_=true;digits=s.substr(0,s.size()-3);
    }
    if(digits.find_first_of(".eE")!=S::npos){require(!explicit_,"integer suffix requires an integer literal");ty="f64";double d;std::istringstream in(digits);in.imbue(std::locale::classic());in>>d;require(bool(in)&&in.eof()&&std::isfinite(d),"nonfinite or invalid f64 literal");std::ostringstream o;o.imbue(std::locale::classic());o<<std::hexfloat<<d;return o.str();}
    ty=signed_?"i64":"u64";uint64_t x=0;auto r=std::from_chars(digits.data(),digits.data()+digits.size(),x);require(r.ec==std::errc()&&r.ptr==digits.data()+digits.size()&&(!signed_||x<=uint64_t(INT64_MAX)),ty+" literal out of range");return S(signed_?"INT64_C(":"UINT64_C(")+std::to_string(x)+")";
}
struct Tok{S v,source;size_t line,col;};
inline S location(const Tok& t){return t.source+":"+num(t.line)+":"+num(t.col)+": ";}
constexpr size_t MAX_SOURCE=2*1024*1024,MAX_TOKENS=250000,MAX_C=16*1024*1024,MAX_EXPR=512000;
inline std::vector<Tok> lex(const S& s,const S& source){
    require(s.size()<=MAX_SOURCE,"source exceeds 2 MiB limit");require(utf8(s),"source is not valid UTF-8");
    std::vector<Tok> out;size_t i=0,l=1,c=1;
    auto advance=[&](){if(s[i++]=='\n'){l++;c=1;}else c++;};
    while(i<s.size()){
        char ch=s[i];if(ch==' '||ch=='\t'||ch=='\r'||ch=='\n'||ch=='\v'||ch=='\f'){advance();continue;}
        if(ch=='#'||(ch=='/'&&i+1<s.size()&&s[i+1]=='/')){while(i<s.size()&&s[i]!='\n')advance();continue;}
        size_t start=i,sl=l,sc=c;
        if(alpha(ch)){advance();while(i<s.size()&&(alpha(s[i])||digit(s[i])))advance();}
        else if(digit(ch)){while(i<s.size()&&digit(s[i]))advance();if(i+1<s.size()&&s[i]=='.'&&digit(s[i+1])){advance();while(i<s.size()&&digit(s[i]))advance();}
           if(i<s.size()&&(s[i]=='e'||s[i]=='E')){size_t j=i+1;if(j<s.size()&&(s[j]=='+'||s[j]=='-'))j++;if(j<s.size()&&digit(s[j])){while(i<=j)advance();while(i<s.size()&&digit(s[i]))advance();}}if(i+3<=s.size()&&is(s.substr(i,3),{"i64","u64"})&&(i+3==s.size()||(!alpha(s[i+3])&&!digit(s[i+3])))){advance();advance();advance();}}
        else if(ch=='"'){advance();bool done=false;while(i<s.size()&&s[i]!='\n'){if(s[i]=='"'){advance();done=true;break;}if(s[i]=='\\'){advance();if(i==s.size()||s[i]=='\n')break;}advance();}require(done,source+":"+num(sl)+":"+num(sc)+": unterminated string");}
        else if(i+1<s.size()&&is(s.substr(i,2),{"->","=>",":=","..","==","!=","<=",">=","&&","||","<<",">>","+=","-=","*=","/=","%="})){advance();advance();}
        else if(S("(){}[]:;,.=+*/<>!%&|^~-").find(ch)!=S::npos)advance();
        else throw Error(source+":"+num(l)+":"+num(c)+": invalid character");
        require(out.size()<MAX_TOKENS,"source exceeds token limit");auto word=s.substr(start,i-start);require(word.rfind("_aev_method_",0)!=0,source+":"+num(sl)+":"+num(sc)+": reserved compiler identifier");out.push_back({word,source,sl,sc});
    }out.push_back({"<eof>",source,l,c});return out;
}
inline S read(const fs::path& p,size_t limit=MAX_SOURCE){
    std::ifstream f(p,std::ios::binary);require(bool(f),"cannot read "+p.string());S data;char buf[8192];while(f){f.read(buf,sizeof buf);auto n=f.gcount();require(data.size()+size_t(n)<=limit,"file exceeds resource limit");data.append(buf,size_t(n));}require(f.eof(),"file read failed: "+p.string());return data;
}
inline void write(const fs::path& p,const S& s){std::ofstream f(p,std::ios::binary|std::ios::trunc);require(bool(f),"cannot write "+p.string());f.write(s.data(),std::streamsize(s.size()));f.close();require(bool(f),"write failed "+p.string());}
// General programs may end with executable statements. Lower them to the
// existing typed entry-point function, preserving original token locations.
// Imported modules remain declaration-only; kernel expressions are parsed by the kernel frontend.
inline S method_symbol(const S& owner,const S& method){return "_aev_method_"+num(owner.size())+"_"+owner+"_"+method;}
inline std::vector<Tok> general_tokens(const std::vector<Tok>& ts,size_t start,bool entry){
    size_t i=start;std::vector<Tok> result;
    auto put=[&](const Tok& at,const S& value){require(result.size()<MAX_TOKENS,"total project token limit exceeded");result.push_back({value,at.source,at.line,at.col});};
    auto copy=[&](size_t first,size_t last){require(last>=first&&last-first<=MAX_TOKENS-result.size(),"total project token limit exceeded");result.insert(result.end(),ts.begin()+first,ts.begin()+last);};
    while(is(ts.at(i).v,{"fn","struct","task","class"})){
        if(ts[i].v=="class"){
            auto at=ts[i++];auto owner=ts.at(i++);require(ident(owner.v),location(owner)+"expected class name");
            require(ts.at(i).v=="{",location(ts.at(i))+"expected class body");
            put(at,"struct");put(owner,owner.v);put(ts[i++],"{");
            // Value classes share record construction and ownership. Methods
            // are statically dispatched ordinary functions with a typed self.
            while(!is(ts.at(i).v,{"fn","}","<eof>"})){put(ts[i],ts[i].v);++i;}
            put(ts.at(i),"}");
            std::set<S> methods;
            while(ts.at(i).v=="fn"){
                auto method=ts.at(i+1);require(ident(method.v)&&methods.insert(method.v).second,location(method)+"invalid or duplicate class method");
                size_t first=i;require(ts.at(i+2).v=="("&&ts.at(i+3).v=="self",location(method)+"method requires self as first parameter");
                require(is(ts.at(i+4).v,{",",")"}),location(ts.at(i+4))+"self type is implicit");
                i+=4;
                while(!is(ts.at(i).v,{"{","=>","}","<eof>"}))++i;
                require(is(ts.at(i).v,{"{","=>"}),location(ts.at(i))+"expected method body");
                if(ts[i].v=="{"){
                    size_t depth=1;++i;while(depth){require(ts.at(i).v!="<eof>",location(ts.at(i))+"unclosed method");if(ts[i].v=="{")++depth;else if(ts[i].v=="}")--depth;++i;}
                }else{
                    auto arrow=ts[i++];size_t body=i,depth=0;
                    while(ts.at(i).v!="<eof>"){
                        auto& t=ts[i];
                        if(!depth&&(is(t.v,{";","}"})||(i>body&&t.line>ts[i-1].line)))break;
                        if(is(t.v,{"(","["}))++depth;else if(is(t.v,{")","]"})){require(depth>0,location(t)+"unbalanced method expression");--depth;}++i;
                    }
                    require(i>body,location(arrow)+"expected expression after =>");if(ts.at(i).v==";")++i;
                }
                std::vector<Tok> part(ts.begin()+first,ts.begin()+i);
                part[1].v=method_symbol(owner.v,method.v);Tok self=part[3],colon=self,ty=self;colon.v=":";ty.v=owner.v;
                part.insert(part.begin()+4,{colon,ty});auto end=ts.at(i);end.v="<eof>";part.push_back(end);
                auto lowered=general_tokens(part,0,false);require(lowered.size()<=MAX_TOKENS-result.size(),"total project token limit exceeded");result.insert(result.end(),lowered.begin(),lowered.end());
            }
            require(ts.at(i).v=="}",location(ts.at(i))+"expected class closing brace (fields must precede methods)");++i;continue;
        }
        size_t first=i;S kind=ts[i].v;bool explicit_result=false,void_result=false;
        while(!is(ts.at(i).v,{"{","=>","<eof>"})){
            if(ts[i].v=="->"){explicit_result=true;void_result=ts.at(i+1).v=="void";}
            ++i;
        }
        require(ts.at(i).v!="<eof>",location(ts.at(i))+"expected function body");
        if(ts[i].v=="=>"){
            auto arrow=ts[i];require(kind!="struct",location(arrow)+"struct requires a field block");
            copy(first,i);
            // Expression bodies default to an unsigned 64-bit result. Explicit
            // types and the ordinary checked return/ownership path remain intact.
            if(!explicit_result){put(arrow,"->");put(arrow,"u64");}
            ++i;size_t body=i;require(!is(ts.at(i).v,{"<eof>",";","}"}),location(arrow)+"expected expression after =>");
            require(ts[i].line==arrow.line,location(ts[i])+"expression must start on the same line as =>");
            std::vector<S> closes;
            for(;ts.at(i).v!="<eof>";++i){
                auto& t=ts[i];
                if(closes.empty()&&(t.v==";"||(i>body&&t.line>ts[i-1].line)))break;
                if(t.v=="("||t.v=="["){require(closes.size()<256,location(t)+"expression nesting exceeds limit");closes.push_back(t.v=="("?")":"]");}
                else if(t.v==")"||t.v=="]"){require(!closes.empty()&&closes.back()==t.v,location(t)+"unbalanced expression body");closes.pop_back();}
                else require(!is(t.v,{"{","}","=>",";"}),location(t)+"expected a single expression after =>");
            }
            require(closes.empty()&&i>body,location(ts.at(i))+"unclosed expression body");
            put(arrow,"{");if(!void_result)put(ts[body],"return");copy(body,i);
            put(ts[i-1],";");put(ts[i-1],"}");if(ts[i].v==";")++i;
        }else{
            size_t depth=1;++i;
            while(depth){
                require(ts.at(i).v!="<eof>",location(ts.at(i))+"unclosed function body");
                if(ts[i].v=="{")depth++;else if(ts[i].v=="}")depth--;++i;
            }
            copy(first,i);
        }
    }
    if(ts.at(i).v!="<eof>"){
        require(entry,location(ts.at(i))+"imported modules must contain only function, task or struct declarations");
        auto at=ts[i];for(auto v:{"fn","main","(",")","->","void","{"})put(at,v);
        copy(i,ts.size()-1);put(ts.back(),"}");
    }
    return result;
}
struct Project{std::vector<Tok> tokens;std::set<fs::path> files;S kind;};
// Read either the filesystem project or an explicit in-memory source snapshot.
template<class Resolve,class Read>
inline Project load_project_from(fs::path entry,Resolve resolve,Read read_source,bool executable=true){
    entry=resolve(entry);auto root=entry.parent_path();Project out;std::set<fs::path> active;size_t total=0;
    std::function<void(fs::path)> visit=[&](fs::path p){
        p=resolve(p);auto rel=p.lexically_relative(root);require(!rel.empty()&&!rel.is_absolute()&&*rel.begin()!="..","import escapes project root: "+p.string());
        require(!active.count(p),"import cycle: "+rel.generic_string());if(out.files.count(p))return;
        require(active.size()<32&&out.files.size()<128,"import graph exceeds resource limit");
        require(p.extension()==".aev","expected .aev module: "+p.string());
        auto data=read_source(p);require(total+data.size()<=MAX_SOURCE,"total project source exceeds 2 MiB");total+=data.size();active.insert(p);out.files.insert(p);
        auto ts=lex(data,rel.generic_string());size_t i=0;
        while(ts[i].v=="import"){
            require(i+2<ts.size()&&ts[i+1].v.front()=='"',location(ts[i])+"expected import \"relative.aev\"");
            S path=decode(ts[i+1].v);fs::path r=fs::u8path(path);
            require(!path.empty()&&!r.is_absolute()&&!r.has_root_name()&&path.find('\\')==S::npos&&path.find(':')==S::npos&&r.extension()==".aev",location(ts[i])+"import must be a relative .aev path using /");
            bool semi=ts[i+2].v==";";
            require(semi||ts[i+2].v=="<eof>"||ts[i+2].line>ts[i+1].line,location(ts[i+2])+"expected newline or ';' after import");
            visit(p.parent_path()/r);i+=semi?3:2;
        }
        if(ts[i].v!="<eof>"){S k=ts[i].v=="kernel"?"kernel":"fn";if(out.kind.empty())out.kind=k;require(out.kind==k,"project must contain one declaration kind: fn or kernel");
            if(k=="kernel")out.tokens.insert(out.tokens.end(),ts.begin()+i,ts.end()-1);
            else {auto part=general_tokens(ts,i,executable&&p==entry);out.tokens.insert(out.tokens.end(),part.begin(),part.end());}require(out.tokens.size()<=MAX_TOKENS,"total project token limit exceeded");}
        active.erase(p);
    };visit(entry);require(!out.kind.empty(),"empty project");out.tokens.push_back({"<eof>",entry.filename().string(),1,1});return out;
}
inline Project load_project(fs::path entry,bool executable=true){
    return load_project_from(entry,[](const fs::path& p){return fs::canonical(p);},
        [](const fs::path& p){require(fs::is_regular_file(p),"expected existing .aev module: "+p.string());return read(p);},executable);
}
inline const std::map<S,int> prec={{"||",1},{"&&",2},{"|",3},{"^",4},{"&",5},{"==",6},{"!=",6},{"<",7},{"<=",7},{">",7},{">=",7},{"<<",8},{">>",8},{"+",9},{"-",9},{"*",10},{"/",10},{"%",10}};
inline int precedence(const S& s){auto i=prec.find(s);return i==prec.end()?0:i->second;}
inline const std::map<S,S> types={{"u64","uint64_t"},{"i64","int64_t"},{"f64","double"},{"bool","bool"},{"str","av_str"},{"void","void"},{"u64s","av_u64s"},{"f64s","av_f64s"},{"sqlite","av_sqlite"},{"stmt","av_stmt"},{"sql_session","av_sql_session"},{"sql_rows","av_sql_rows"},{"dict_u64","av_dict"},{"dict_i64","av_dict"},{"dict_f64","av_dict"},{"dict_bool","av_dict"},{"dict_str","av_dict"},{"ParseU64","av_parse_u64_result"},{"ParseI64","av_parse_i64_result"},{"task_u64","av_task"},{"TaskResultU64","av_task_result_u64"},{"task_i64","av_task"},{"TaskResultI64","av_task_result_i64"},{"task_f64","av_task"},{"TaskResultF64","av_task_result_f64"},{"task_bool","av_task"},{"TaskResultBOOL","av_task_result_bool"}};
inline bool managed(const S& t){return is(t,{"str","u64s","f64s","sqlite","stmt","sql_session","sql_rows","dict_u64","dict_i64","dict_f64","dict_bool","dict_str","task_u64","task_i64","task_f64","task_bool"});}
struct ParserBase{
    const std::vector<Tok>& ts;size_t i=0,depth=0;
    explicit ParserBase(const std::vector<Tok>& t):ts(t){}
    const Tok& t()const{return ts.at(i);}
    [[noreturn]] void fail(const S& s)const{throw Error(location(t())+s);}
    Tok take(){if(t().v=="<eof>")fail("unexpected end of file");return ts[i++];}
    bool accept(const S& s){if(t().v==s){take();return true;}return false;}
    void expect(const S& s){if(!accept(s))fail("expected '"+s+"', got '"+t().v+"'");}
    struct Guard{ParserBase& p;explicit Guard(ParserBase& q):p(q){if(++p.depth>256)p.fail("parser nesting exceeds limit");}~Guard(){--p.depth;}};
};
}
