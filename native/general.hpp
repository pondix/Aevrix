#pragma once
#include "builtins.hpp"
namespace av {
struct Value{S ty,cn;};
using Values=std::vector<Value>;
struct Expr{S ty,cn;Lines pre;Values owned;};
struct Param{S name,ty;bool vec=false;};
struct Fn{S name,result;std::vector<Param> args;Lines body;
    S signature()const{Lines p;for(auto& x:args)p.push_back(types.at(x.ty)+" v_"+x.name);return types.at(result)+" avg_"+name+"("+(p.empty()?"void":join(p,", "))+")";}
};
inline bool reserved(const S& s){return types.count(s)||builtins.count(s)||is(s,{"import","fn","kernel","let","var","return","if","else","while","for","in","range","break","continue","true","false"});}
inline Lines release(const Values& vals){Lines l;for(auto i=vals.rbegin();i!=vals.rend();++i)l.push_back("av_release_"+i->ty+"("+i->cn+");");return l;}
inline Values combine(Values a,const Values& b){a.insert(a.end(),b.begin(),b.end());return a;}
inline Lines plus(Lines a,const Lines& b){append(a,b);return a;}
struct Var{S ty,cn;bool mutable_=false;};
struct General : ParserBase{
    std::map<S,Fn> funcs;Lines order;std::set<S> runtime_units={"av_runtime"};std::map<S,Signature> externs;std::map<S,Var> vars;
    S result="void";size_t seq=0,generated=0;std::vector<Values> scopes;std::vector<size_t> loops;
    explicit General(const std::vector<Tok>& t):ParserBase(t){}
    S name(){auto x=take();if(!ident(x.v)||reserved(x.v))throw Error(location(x)+"invalid identifier "+x.v);return x.v;}
    S typ(bool allowVoid=false){auto x=take();if(!types.count(x.v)||(!allowVoid&&x.v=="void"))throw Error(location(x)+"invalid type");return x.v;}
    Fn signature(){expect("fn");Fn f;f.name=name();expect("(");std::set<S> seen;if(!accept(")"))while(true){S n=name();expect(":");S ty=typ();if(!seen.insert(n).second)fail("duplicate parameter "+n);f.args.push_back({n,ty});if(accept(")"))break;expect(",");}expect("->");f.result=typ(true);return f;}
    S fresh(){require(seq<MAX_TOKENS,"generated temporary limit exceeded");return "l"+num(++seq);}
    Values live(size_t first=0){Values a;for(size_t n=first;n<scopes.size();n++)a=combine(std::move(a),scopes[n]);return a;}
    Expr temp(S ty,S code,Lines pre={},Values owned={}){
        if(ty=="void")return {ty,code,std::move(pre),std::move(owned)};
        S n=fresh();pre.push_back(types.at(ty)+" "+n+" = "+code+";");if(managed(ty))owned.push_back({ty,n});
        // Bound intermediate statements before repeated concatenation becomes unbounded.
        require(pre.size()<MAX_TOKENS,"expression temporary limit exceeded");generated+=pre.back().size();require(generated<MAX_C,"generated C exceeds 16 MiB");return {ty,n,std::move(pre),std::move(owned)};
    }
    std::pair<S,Lines> scalar(Expr e){S n=fresh();e.pre.push_back(types.at(e.ty)+" "+n+" = "+e.cn+";");append(e.pre,release(e.owned));return {n,std::move(e.pre)};}
    std::pair<Lines,bool> block(){
        Guard guard(*this);expect("{");auto old=vars;Lines lines;bool guaranteed=false;scopes.emplace_back();
        while(!accept("}")){if(guaranteed)fail("unreachable statement");auto s=statement();append(lines,s.first);guaranteed=s.second;require(lines.size()<MAX_TOKENS,"statement limit exceeded");}
        auto local=std::move(scopes.back());scopes.pop_back();vars=std::move(old);if(!guaranteed)append(lines,release(local));return {std::move(lines),guaranteed};
    }
    S retain(const Expr& e){return managed(e.ty)?"av_retain_"+e.ty+"("+e.cn+")":e.cn;}
    std::pair<Lines,bool> statement(){
        if(is(t().v,{"let","var"})){
            bool m=take().v=="var";S n=name();if(vars.count(n))fail("duplicate variable "+n);S declared=accept(":")?typ():"";expect("=");auto e=expr();expect(";");
            if(e.ty=="void"||(!declared.empty()&&declared!=e.ty))fail("invalid initializer type");
            S cn=fresh();vars[n]={e.ty,cn,m};if(managed(e.ty))scopes.back().push_back({e.ty,cn});e.pre.push_back(types.at(e.ty)+" "+cn+" = "+retain(e)+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
        }
        if(accept("return")){
            if(accept(";")){if(result!="void")fail("return value required");return {plus(release(live()),{"av_fast_leave();","return;"}),true};}
            auto e=expr();expect(";");if(e.ty!=result||e.ty=="void")fail("expected return type "+result);S cn=fresh();e.pre.push_back(types.at(e.ty)+" "+cn+" = "+retain(e)+";");append(e.pre,release(e.owned));append(e.pre,release(live()));append(e.pre,{"av_fast_leave();","return "+cn+";"});return {std::move(e.pre),true};
        }
        if(accept("if")){
            expect("(");auto c=expr();expect(")");if(c.ty!="bool")fail("if condition must be bool");auto p=scalar(std::move(c));auto b=block();p.second.push_back("if ("+p.first+") {");append(p.second,indent(b.first));p.second.push_back("}");bool r=false;
            if(accept("else")){auto a=block();append(p.second,{"else {"});append(p.second,indent(a.first));p.second.push_back("}");r=a.second;}return {std::move(p.second),b.second&&r};
        }
        if(accept("while")){
            expect("(");auto c=expr();expect(")");if(c.ty!="bool")fail("while condition must be bool");auto p=scalar(std::move(c));loops.push_back(scopes.size());auto b=block();loops.pop_back();Lines l={"while (true) {"};append(l,indent(p.second));l.push_back("    if (!("+p.first+")) break;");append(l,indent(b.first));l.push_back("}");return {std::move(l),false};
        }
        if(accept("for")){
            expect("(");S n=name();expect("in");expect("range");expect("(");auto s=expr();expect(",");auto e=expr();expect(")");expect(")");if(s.ty!="u64"||e.ty!="u64")fail("range bounds must be u64");if(vars.count(n))fail("duplicate variable "+n);
            auto lo=scalar(std::move(s)),hi=scalar(std::move(e));S cn=fresh();vars[n]={"u64",cn,false};loops.push_back(scopes.size());auto b=block();loops.pop_back();vars.erase(n);
            append(lo.second,hi.second);lo.second.push_back("for (uint64_t "+cn+"="+lo.first+"; "+cn+"<"+hi.first+"; ++"+cn+") {");append(lo.second,indent(b.first));lo.second.push_back("}");return {std::move(lo.second),false};
        }
        if(is(t().v,{"break","continue"})){S v=take().v;expect(";");if(loops.empty())fail(v+" outside loop");return {plus(release(live(loops.back())),{v+";"}),true};}
        if(vars.count(t().v)&&ts.at(i+1).v=="["){
            Var v=vars.at(take().v);if(!is(v.ty,{"u64s","f64s"}))fail("indexing requires an array");expect("[");auto ix=expr();expect("]");expect("=");auto e=expr();expect(";");S ty=v.ty.substr(0,v.ty.size()-1);
            if(ix.ty!="u64"||e.ty!=ty)fail("array index or element type mismatch");append(ix.pre,e.pre);ix.pre.push_back("av_set_"+ty+"("+v.cn+", "+ix.cn+", "+e.cn+");");append(ix.pre,release(combine(ix.owned,e.owned)));return {std::move(ix.pre),false};
        }
        if(vars.count(t().v)&&ts.at(i+1).v=="="){
            Var v=vars.at(take().v);expect("=");auto e=expr();expect(";");if(!v.mutable_||v.ty!=e.ty)fail("assignment requires a mutable variable of matching type");
            if(managed(v.ty)){S tmp=fresh();append(e.pre,{types.at(v.ty)+" "+tmp+"=av_retain_"+v.ty+"("+e.cn+");","av_release_"+v.ty+"("+v.cn+");",v.cn+"="+tmp+";"});}
            else e.pre.push_back(v.cn+" = "+e.cn+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
        }
        auto e=expr();expect(";");if(e.ty!="void")fail("unused non-void expression; bind its result");e.pre.push_back(e.cn+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
    }
    Expr expr(int min=1){
        Guard guard(*this);Tok token=take();S v=token.v;Expr a;
        if(v=="("){a=expr();expect(")");}
        else if(is(v,{"!","-","~"})){auto x=expr(11);if((v=="!"&&x.ty!="bool")||(v=="~"&&x.ty!="u64")||(v=="-"&&!is(x.ty,{"u64","f64","i64"})))fail("invalid unary operand");
            S code=v=="-"&&x.ty=="i64"?"av_ineg("+x.cn+")":"("+v+x.cn+")";a=temp(x.ty,code,std::move(x.pre),std::move(x.owned));}
        else if(is(v,{"true","false"}))a={"bool",v,{},{}};
        else if(v.front()=='"')a={"str","av_borrow("+cstr(decode(v))+")",{},{}};
        else if(digit(v.front())){a.cn=literal(v,a.ty);}
        else if(vars.count(v)){auto x=vars.at(v);a={x.ty,x.cn,{},{}};}
        else if(funcs.count(v)||builtins.count(v)||externs.count(v)){
            Signature f;bool raw=builtins.count(v)>0;if(raw){f=builtins.at(v);auto deps=builtin_units(v);runtime_units.insert(deps.begin(),deps.end());}else if(externs.count(v))f=externs.at(v);else{auto& x=funcs.at(v);f={ {},x.result,"avg_"+v};for(auto& p:x.args)f.args.push_back(p.ty);}
            expect("(");std::vector<Expr> args;if(!accept(")"))while(true){args.push_back(expr());if(accept(")"))break;expect(",");}
            if(v=="print"&&args.size()==1&&is(args[0].ty,{"str","u64","f64","bool","i64"})){f.args={args[0].ty};f.cn=args[0].ty=="str"?"av_print":"av_print_"+args[0].ty;}
            Lines actual,values,pre;Values owned;for(auto& x:args){actual.push_back(x.ty);values.push_back(x.cn+(raw&&x.ty=="str"?".data":""));append(pre,x.pre);owned=combine(std::move(owned),x.owned);}
            if(actual!=f.args)fail(v+" expects ("+join(f.args,", ")+")");S code=f.cn+"("+join(values,", ")+")";
            if(raw&&f.result=="str")code=(is(v,{"arg","env"})?"av_borrow(":"av_take_str(")+code+")";
            a=temp(f.result,code,std::move(pre),std::move(owned));
        }else throw Error(location(token)+"unknown expression "+v);
        while(accept("[")){auto ix=expr();expect("]");if(!is(a.ty,{"u64s","f64s"})||ix.ty!="u64")fail("numeric array and u64 index required");S ty=a.ty.substr(0,a.ty.size()-1);a=temp(ty,"av_get_"+ty+"("+a.cn+", "+ix.cn+")",plus(std::move(a.pre),ix.pre),combine(std::move(a.owned),ix.owned));}
        while(precedence(t().v)>=min){
            S op=take().v;auto b=expr(precedence(op)+1);if(a.ty!=b.ty||a.ty=="void")fail("operand types must match");if(is(a.ty,{"u64s","f64s","sqlite","stmt"}))fail("managed handles cannot be compared");
            S ty=a.ty,code;
            if(ty=="str"){if(!is(op,{"==","!="}))fail("strings only support equality; use concat()");ty="bool";code="(strcmp("+a.cn+".data, "+b.cn+".data) "+op+" 0)";}
            else if(is(op,{"&&","||"})){
                if(ty!="bool")fail("logical operands must be bool");auto prev=temp("bool",a.cn,std::move(a.pre));S g=op=="&&"?prev.cn:"!"+prev.cn;append(prev.pre,release(a.owned));prev.pre.push_back("if ("+g+") {");append(prev.pre,indent(b.pre));prev.pre.push_back("    "+prev.cn+" = "+b.cn+";");append(prev.pre,indent(release(b.owned)));prev.pre.push_back("}");a=std::move(prev);continue;
            }else if(is(op,{"&","|","^","<<",">>"})){
                if(ty!="u64")fail("bitwise operators require u64");if(is(op,{"<<",">>"}))code="("+a.cn+" "+op+" ("+b.cn+" & UINT64_C(63)))";
            }else if(is(op,{"==","!=","<","<=",">",">="})){
                if(ty=="bool"&&!is(op,{"==","!="}))fail("invalid bool comparison");ty="bool";
            }else{
                if(!is(ty,{"u64","f64","i64"}))fail("numeric operands required");
                if(ty=="i64"){static const std::map<S,S> m={{"+","add"},{"-","sub"},{"*","mul"},{"/","div"},{"%","mod"}};code="av_i"+m.at(op)+"("+a.cn+", "+b.cn+")";}
                else if(op=="%"&&ty!="u64")fail("remainder requires u64");
                else if(ty=="u64"&&is(op,{"/","%"}))code=S("av_fast_")+(op=="/"?"div":"mod")+"("+a.cn+", "+b.cn+")";
            }
            if(code.empty())code="("+a.cn+" "+op+" "+b.cn+")";a=temp(ty,code,plus(std::move(a.pre),b.pre),combine(std::move(a.owned),b.owned));
        }return a;
    }
    S generate(const S& wrappers){
        while(t().v!="<eof>"){auto f=signature();require(!funcs.count(f.name)&&!externs.count(f.name),"duplicate function "+f.name);order.push_back(f.name);funcs.emplace(f.name,std::move(f));expect("{");size_t depth=1;while(depth){S v=take().v;if(v=="{")depth++;else if(v=="}")depth--;}}
        i=0;require(!funcs.empty(),"expected a function");while(t().v!="<eof>"){
            auto f=signature();result=f.result;vars.clear();scopes.clear();loops.clear();for(auto& p:f.args)vars[p.name]={p.ty,"v_"+p.name,false};auto b=block();if(result!="void"&&!b.second)fail("function "+f.name+" may finish without returning");
            f.body={"av_fast_enter();"};append(f.body,b.first);if(!b.second)f.body.push_back("av_fast_leave();");funcs.at(f.name).body=std::move(f.body);
        }
        Lines l={"/* Generated Aevrix C11. Runtime must be included. */","#include \"av_runtime.h\"",wrappers};
        for(auto& n:order)l.push_back(funcs.at(n).signature()+";");for(auto& n:order){auto& f=funcs.at(n);l.push_back(f.signature()+" {");append(l,indent(f.body));l.push_back("}");}
        require(funcs.count("main"),"standalone program requires fn main() -> u64 or void");auto& main=funcs.at("main");require(main.args.empty()&&is(main.result,{"u64","void"}),"standalone program requires fn main() -> u64 or void");
        append(l,{"int main(int argc, char **argv) {","    av_init(argc, argv);"});if(main.result=="void")append(l,{"    avg_main();","    return 0;"});else append(l,{"    uint64_t result = avg_main();","    return result <= 255 ? (int)result : 255;"});l.push_back("}");return join(l,"\n")+"\n";
    }
};
}
