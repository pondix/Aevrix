#pragma once
#include "generics.hpp"
namespace av {
struct Value{S ty,cn;};
using Values=std::vector<Value>;
struct Expr{S ty,cn;Lines pre;Values owned;S length_of;};
struct Param{S name,ty;bool vec=false;};
struct Fn{S name,result;bool task=false;std::vector<Param> args;Lines body;
    S signature(const std::map<S,S>& ct=types)const{Lines p;for(auto& x:args)p.push_back(ct.at(x.ty)+" v_"+x.name);return ct.at(result)+" avg_"+name+"("+(p.empty()?"void":join(p,", "))+")";}
};
inline bool reserved(const S& s){return types.count(s)||builtins.count(s)||is(s,{"import","fn","struct","class","task","kernel","try","let","var","return","if","else","while","for","in","range","break","continue","true","false"});}
inline Lines release(const Values& vals){Lines l;for(auto i=vals.rbegin();i!=vals.rend();++i)l.push_back("av_release_"+i->ty+"("+i->cn+");");return l;}
inline Values combine(Values a,const Values& b){a.insert(a.end(),b.begin(),b.end());return a;}
inline Lines plus(Lines a,const Lines& b){append(a,b);return a;}
struct Record{std::vector<Param> fields;size_t weight=0;bool owned=false,builtin=false;size_t depth=1;};
struct Var{S ty,cn;bool mutable_=false;};
struct General : ParserBase{
    std::map<S,Fn> funcs;Lines order;std::set<S> runtime_units={"av_runtime"};std::map<S,Signature> externs;std::map<S,Var> vars;
    std::set<std::pair<S,S>> proven_indices;
    std::map<S,S> ctypes=types;std::map<S,Record> records;Lines record_order;
    bool in_task=false;
    S result="void";size_t seq=0,generated=0;std::vector<Values> scopes;std::vector<size_t> loops;
    explicit General(const std::vector<Tok>& t):ParserBase(t){
        records["ParseU64"]={{{"ok","bool"},{"value","u64"}},2,false,true};
        records["ParseI64"]={{{"ok","bool"},{"value","i64"}},2,false,true};
        records["TaskResultU64"]={{{"ok","bool"},{"value","u64"}},2,false,true};
        records["TaskResultI64"]={{{"ok","bool"},{"value","i64"}},2,false,true};
        records["TaskResultF64"]={{{"ok","bool"},{"value","f64"}},2,false,true};
        records["TaskResultBOOL"]={{{"ok","bool"},{"value","bool"}},2,false,true};
    }
    bool immutable_array(const S& cn)const{
        for(const auto& [name,v]:vars)if(v.cn==cn&&!v.mutable_&&is(v.ty,{"u64s","f64s"}))return true;
        return false;
    }
    bool index_proven(const S& array,const S& ix)const{return proven_indices.count({ix,array})>0;}
    bool dictionary(const S& ty)const{return is(ty,{"dict_u64","dict_i64","dict_f64","dict_bool","dict_str"});}
    bool owns(const S& ty)const{return managed(ty)||(records.count(ty)&&records.at(ty).owned);}
    S ctype(const S& ty)const{return ctypes.at(ty);}
    S name(){auto x=take();if(!ident(x.v)||reserved(x.v)||records.count(x.v))throw Error(location(x)+"invalid identifier "+x.v);return x.v;}
    S typ(bool allowVoid=false){auto x=take();if(!ctypes.count(x.v)||(!allowVoid&&x.v=="void"))throw Error(location(x)+"invalid type");return x.v;}
    bool scalar_type(const S& ty)const{return is(ty,{"u64","i64","f64","bool"});}
    S task_field(const S& ty)const{return ty=="bool"?"boolean":ty;}
    Fn signature(){Fn f;f.task=accept("task");if(!f.task)expect("fn");f.name=name();expect("(");std::set<S> seen;if(!accept(")"))while(true){S n=name();S ty=accept(":")?typ():"u64";if(!seen.insert(n).second)fail("duplicate parameter "+n);f.args.push_back({n,ty});if(accept(")"))break;expect(",");}f.result=accept("->")?typ(true):"void";if(f.task){if(f.name=="main"||!scalar_type(f.result)||f.args.size()>8)fail("task requires a scalar result and at most eight scalar parameters");for(auto& p:f.args)if(!scalar_type(p.ty))fail("task parameters must be scalar");}return f;}
    Record record_decl(S& n){
        expect("struct");auto token=take();n=token.v;
        if(!ident(n)||reserved(n)||externs.count(n))fail("invalid struct name "+n);
        expect("{");Record r;std::set<S> seen;
        while(!accept("}")){
            auto f=take();if(!ident(f.v)||!seen.insert(f.v).second)fail("invalid or duplicate field "+f.v);
            expect(":");S ty=typ();r.weight+=records.count(ty)?records.at(ty).weight:1;
            r.owned=r.owned||owns(ty);if(records.count(ty))r.depth=std::max(r.depth,records.at(ty).depth+1);r.fields.push_back({f.v,ty});
            if(r.fields.size()>32||r.weight>64||r.depth>8)fail("struct exceeds 32 fields, 64 expanded fields or depth eight");
            if(accept(",")||accept(";"))continue;
            if(!boundary())fail("expected comma or newline after struct field");
        }
        if(r.fields.empty())fail("struct must contain a field");return r;
    }
    const Param& field(const S& ty,const S& n){
        if(!records.count(ty))fail("field access requires a struct");
        for(auto& f:records.at(ty).fields)if(f.name==n)return f;fail("unknown field "+n+" on "+ty);
    }
    S field_name(const S& ty,const S& n){return records.at(ty).builtin?n:"f_"+n;}
    Lines record_definitions(){
        Lines l;
        for(auto& n:record_order){auto& r=records.at(n);auto ct=ctype(n);
            l.push_back("typedef struct {");for(auto& f:r.fields)l.push_back("    "+ctype(f.ty)+" f_"+f.name+";");l.push_back("} "+ct+";");
            if(r.owned){
                l.push_back("static inline "+ct+" av_retain_"+n+"("+ct+" x) {");
                for(auto& f:r.fields)if(owns(f.ty))l.push_back("    x.f_"+f.name+" = av_retain_"+f.ty+"(x.f_"+f.name+");");
                l.push_back("    return x;");l.push_back("}");
                l.push_back("static inline void av_release_"+n+"("+ct+" x) {");
                for(auto f=r.fields.rbegin();f!=r.fields.rend();++f)if(owns(f->ty))l.push_back("    av_release_"+f->ty+"(x.f_"+f->name+");");
                l.push_back("}");
            }
            Lines params,vals;for(auto& f:r.fields){params.push_back(ctype(f.ty)+" a_"+f.name);vals.push_back(owns(f.ty)?"av_retain_"+f.ty+"(a_"+f.name+")":"a_"+f.name);}
            l.push_back("static inline "+ct+" av_make_"+n+"("+join(params,", ")+") { return ("+ct+"){"+join(vals,", ")+"}; }");
        }return l;
    }
    void skip_body(){expect("{");size_t depth=1;while(depth){S v=take().v;if(v=="{")depth++;else if(v=="}")depth--;}}
    S fresh(){require(seq<MAX_TOKENS,"generated temporary limit exceeded");return "l"+num(++seq);}
    Values live(size_t first=0){Values a;for(size_t n=first;n<scopes.size();n++)a=combine(std::move(a),scopes[n]);return a;}
    Expr temp(S ty,S code,Lines pre={},Values owned={}){
        if(ty=="void")return {ty,code,std::move(pre),std::move(owned)};
        S n=fresh();pre.push_back(ctype(ty)+" "+n+" = "+code+";");if(owns(ty))owned.push_back({ty,n});
        // Bound intermediate statements before repeated concatenation becomes unbounded.
        require(pre.size()<MAX_TOKENS,"expression temporary limit exceeded");generated+=pre.back().size();require(generated<MAX_C,"generated C exceeds 16 MiB");return {ty,n,std::move(pre),std::move(owned)};
    }
    std::pair<S,Lines> scalar(Expr e){S n=fresh();e.pre.push_back(ctype(e.ty)+" "+n+" = "+e.cn+";");append(e.pre,release(e.owned));return {n,std::move(e.pre)};}
    std::pair<Lines,bool> block(){
        Guard guard(*this);expect("{");auto old=vars;Lines lines;bool guaranteed=false;scopes.emplace_back();
        while(!accept("}")){if(guaranteed)fail("unreachable statement");auto s=statement();append(lines,s.first);guaranteed=s.second;require(lines.size()<MAX_TOKENS,"statement limit exceeded");}
        auto local=std::move(scopes.back());scopes.pop_back();vars=std::move(old);if(!guaranteed)append(lines,release(local));return {std::move(lines),guaranteed};
    }
    // Transfer a compiler-owned expression result into its destination. Other
    // owned intermediates must still be released; borrowed values retain as before.
    S consume(Expr& e){
        if(!owns(e.ty))return e.cn;
        auto found=std::find_if(e.owned.begin(),e.owned.end(),[&](const Value& v){return v.cn==e.cn&&v.ty==e.ty;});
        if(found!=e.owned.end()){e.owned.erase(found);return e.cn;}
        return "av_retain_"+e.ty+"("+e.cn+")";
    }
    // A statement ends at ';', a closing brace, EOF, or a newline.
    // Expressions still consume their complete operators and arguments.
    bool boundary()const{return t().v=="}"||t().v=="<eof>"||(i>0&&t().source==ts[i-1].source&&t().line>ts[i-1].line);}
    void end_statement(){if(!accept(";")&&!boundary())fail("expected newline or ';' after statement");}
    std::pair<Lines,bool> statement(){
        Guard guard(*this);
        if(is(t().v,{"let","var"})||(ident(t().v)&&ts.at(i+1).v==":=")){
            bool short_decl=ts.at(i+1).v==":=";bool m=short_decl||take().v=="var";S n=name();if(vars.count(n))fail("duplicate variable "+n);
            S declared;if(short_decl)expect(":=");else{declared=accept(":")?typ():"";expect("=");}
            bool propagate=accept("try");auto e=expr();end_statement();
            if(propagate){
                // A failed Result is returned from the enclosing function.
                // Restricted to binding statements so no partially evaluated
                // sibling expression can escape deterministic cleanup.
                if(in_task||!records.count(e.ty)||result!=e.ty)fail("try requires a result record matching the enclosing function return type");
                const auto& ok=field(e.ty,"ok");const auto& value=field(e.ty,"value");
                if(ok.ty!="bool")fail("try requires bool ok field");
                S r=fresh(),ty=e.ty;Lines pre=std::move(e.pre);
                pre.push_back(ctype(ty)+" "+r+" = "+e.cn+";");
                if(owns(ty))pre.back()=ctype(ty)+" "+r+" = "+consume(e)+";";
                append(pre,release(e.owned));
                pre.push_back("if (!"+r+"."+field_name(ty,"ok")+") {");
                append(pre,indent(live().empty()?Lines{}:release(live())));
                pre.push_back("    av_fast_leave();");pre.push_back("    return "+r+";");pre.push_back("}");
                S code=r+"."+field_name(ty,"value");
                if(owns(value.ty))code="av_retain_"+value.ty+"("+code+")";
                Values values;if(owns(ty))values.push_back({ty,r});
                e=temp(value.ty,code,std::move(pre),std::move(values));
            }
            if(e.ty=="void"||(!declared.empty()&&declared!=e.ty))fail("invalid initializer type");
            S cn=fresh();vars[n]={e.ty,cn,m};if(owns(e.ty))scopes.back().push_back({e.ty,cn});e.pre.push_back(ctype(e.ty)+" "+cn+" = "+consume(e)+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
        }
        if(accept("return")){
            if(accept(";")||boundary()){if(result!="void")fail("return value required");return {plus(release(live()),{"av_fast_leave();","return;"}),true};}
            auto e=expr();end_statement();if(e.ty!=result||e.ty=="void")fail("expected return type "+result);S cn=fresh();e.pre.push_back(ctype(e.ty)+" "+cn+" = "+consume(e)+";");append(e.pre,release(e.owned));append(e.pre,release(live()));append(e.pre,{"av_fast_leave();","return "+cn+";"});return {std::move(e.pre),true};
        }
        if(accept("if")){
            auto c=expr();if(c.ty!="bool")fail("if condition must be bool");auto p=scalar(std::move(c));auto b=block();p.second.push_back("if ("+p.first+") {");append(p.second,indent(b.first));p.second.push_back("}");bool r=false;
            if(accept("else")){auto a=t().v=="if"?statement():block();append(p.second,{"else {"});append(p.second,indent(a.first));p.second.push_back("}");r=a.second;}return {std::move(p.second),b.second&&r};
        }
        if(accept("while")){
            auto c=expr();if(c.ty!="bool")fail("while condition must be bool");auto p=scalar(std::move(c));loops.push_back(scopes.size());auto b=block();loops.pop_back();Lines l={"while (true) {"};append(l,indent(p.second));l.push_back("    if (!("+p.first+")) break;");append(l,indent(b.first));l.push_back("}");return {std::move(l),false};
        }
        if(accept("for")){
            bool paren=accept("(");S n=name();expect("in");
            Expr s,e,step;bool stepped=false;
            if(accept("range")){
                expect("(");s=expr();
                if(accept(",")){e=expr();if(accept(",")){step=expr();stepped=true;}}
                else{e=std::move(s);s={"u64","UINT64_C(0)",{}, {}};}expect(")");
            }else{
                auto a=expr();
                if(accept("..")){
                    s=std::move(a);e=expr();if(accept("by")){step=expr();stepped=true;}
                }else{
                    if(paren)expect(")");if(!is(a.ty,{"u64s","f64s"}))fail("for requires a numeric array or range");if(vars.count(n))fail("duplicate variable "+n);
                    S holder=fresh(),ix=fresh(),el=fresh(),ty=a.ty.substr(0,a.ty.size()-1);
                    a.pre.push_back(ctype(a.ty)+" "+holder+" = "+consume(a)+";");append(a.pre,release(a.owned));
                    scopes.push_back(Values{{a.ty,holder}});vars[n]={ty,el,false};loops.push_back(scopes.size());
                    auto b=block();loops.pop_back();vars.erase(n);scopes.pop_back();
                    a.pre.push_back("for (uint64_t "+ix+"=0; "+ix+"<"+holder+".len; ++"+ix+") {");
                    a.pre.push_back("    "+ctype(ty)+" "+el+" = "+holder+".data["+ix+"];");
                    append(a.pre,indent(b.first));a.pre.push_back("}");append(a.pre,release(Values{{a.ty,holder}}));return {std::move(a.pre),false};
                }
            }
            if(paren)expect(")");if(s.ty!="u64"||e.ty!="u64"||(stepped&&step.ty!="u64"))fail("range bounds and step must be u64");if(vars.count(n))fail("duplicate variable "+n);
            S bounded=e.length_of;auto lo=scalar(std::move(s)),hi=scalar(std::move(e));S cn=fresh(),inc="++"+cn;append(lo.second,hi.second);
            if(stepped){auto st=scalar(std::move(step));append(lo.second,st.second);lo.second.push_back("if ("+st.first+" == 0) av_fail(\"range step must be positive\");");inc=cn+" = ("+hi.first+" - "+cn+" <= "+st.first+") ? "+hi.first+" : "+cn+" + "+st.first;}
            vars[n]={"u64",cn,false};loops.push_back(scopes.size());
            // The immutable descriptor lives throughout the body. Every
            // iteration satisfies index < the captured upper length; its
            // descriptor and the induction variable cannot be reassigned.
            if(!bounded.empty())proven_indices.emplace(cn,bounded);
            auto b=block();if(!bounded.empty())proven_indices.erase({cn,bounded});
            loops.pop_back();vars.erase(n);
            lo.second.push_back("for (uint64_t "+cn+"="+lo.first+"; "+cn+"<"+hi.first+"; "+inc+") {");append(lo.second,indent(b.first));lo.second.push_back("}");return {std::move(lo.second),false};
        }
        if(is(t().v,{"break","continue"})){S v=take().v;end_statement();if(loops.empty())fail(v+" outside loop");return {plus(release(live(loops.back())),{v+";"}),true};}
        if(vars.count(t().v)&&ts.at(i+1).v=="."&&(i+3>=ts.size()||ts[i+3].v!="(")){
            // A standalone expression has no result consumer; only field assignment is valid here.
            auto v=vars.at(take().v);expect(".");S n=take().v;auto f=field(v.ty,n);S lhs=v.cn+"."+field_name(v.ty,n);
            if(!v.mutable_)fail("field assignment requires a mutable struct variable");
            S op=take().v;if(!assignment_op(op))fail("expected field assignment");
            Expr e;if(op=="=")e=expr();else e=binary({f.ty,lhs,{},{}},op.substr(0,1),expr());
            end_statement();if(e.ty!=f.ty)fail("field assignment requires matching type");
            if(owns(f.ty)){S tmp=fresh();append(e.pre,{ctype(f.ty)+" "+tmp+" = "+consume(e)+";","av_release_"+f.ty+"("+lhs+");",lhs+" = "+tmp+";"});}
            else e.pre.push_back(lhs+" = "+e.cn+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
        }
        if(vars.count(t().v)&&ts.at(i+1).v=="["){
            Var v=vars.at(take().v);
            if(dictionary(v.ty)){
                runtime_units.insert("av_dict");expect("[");auto key=expr();expect("]");if(key.ty!="str")fail("dictionary key must be str");S op=take().v;if(!assignment_op(op))fail("expected dictionary assignment");
                S k=fresh(),ty=v.ty.substr(5);key.pre.push_back("av_str "+k+" = "+consume(key)+";");append(key.pre,release(key.owned));
                Expr e;if(op=="=")e=expr();else{S code="av_dict_get_"+ty+"("+v.cn+", "+k+".data)";if(ty=="str")code="av_take_str("+code+")";e=binary(temp(ty,code),op.substr(0,1),expr());}
                end_statement();if(e.ty!=ty)fail("dictionary value type mismatch");
                append(key.pre,e.pre);key.pre.push_back("av_dict_put_"+ty+"("+v.cn+", "+k+".data, "+e.cn+(ty=="str"?".data":"")+");");append(key.pre,release(e.owned));key.pre.push_back("av_release_str("+k+");");return {std::move(key.pre),false};
            }
            if(!is(v.ty,{"u64s","f64s"}))fail("indexing requires an array or dictionary");expect("[");auto ix=expr();expect("]");S op=take().v;if(!assignment_op(op))fail("expected array assignment");if(ix.ty!="u64")fail("array index must be u64");S ty=v.ty.substr(0,v.ty.size()-1);
            bool proven=ix.pre.empty()&&index_proven(v.cn,ix.cn);auto index=scalar(std::move(ix));Expr e;
            if(op=="=")e=expr();
            else {auto old=temp(ty,proven?v.cn+".data["+index.first+"]":"av_get_"+ty+"("+v.cn+", "+index.first+")");e=binary(std::move(old),op.substr(0,1),expr());}
            end_statement();if(e.ty!=ty)fail("array element type mismatch");append(index.second,e.pre);index.second.push_back(proven?v.cn+".data["+index.first+"] = "+e.cn+";":"av_set_"+ty+"("+v.cn+", "+index.first+", "+e.cn+");");append(index.second,release(e.owned));return {std::move(index.second),false};
        }
        if(vars.count(t().v)&&assignment_op(ts.at(i+1).v)){
            Var v=vars.at(take().v);S op=take().v;if(!v.mutable_)fail("assignment requires a mutable variable");auto e=expr();if(op!="=")e=binary({v.ty,v.cn,{},{}},op.substr(0,1),std::move(e));end_statement();if(v.ty!=e.ty)fail("assignment requires matching type");
            if(owns(v.ty)){S tmp=fresh();append(e.pre,{ctype(v.ty)+" "+tmp+"="+consume(e)+";","av_release_"+v.ty+"("+v.cn+");",v.cn+"="+tmp+";"});}
            else e.pre.push_back(v.cn+" = "+e.cn+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
        }
        auto e=expr();end_statement();if(e.ty!="void")fail("unused non-void expression; bind its result");e.pre.push_back(e.cn+";");append(e.pre,release(e.owned));return {std::move(e.pre),false};
    }
    bool assignment_op(const S& op){return is(op,{"=","+=","-=","*=","/=","%="});}
    Expr binary(Expr a,const S& op,Expr b){
        if(a.ty!=b.ty||a.ty=="void")fail("operand types must match");if(records.count(a.ty)||dictionary(a.ty)||is(a.ty,{"task_u64","task_i64","task_f64","task_bool"})||is(a.ty,{"u64s","f64s","sqlite","stmt","sql_session","sql_rows"}))fail("managed handles cannot be compared");
            S ty=a.ty,code;
            if(ty=="str"){if(op=="+"){S code="av_take_str(av_concat("+a.cn+".data, "+b.cn+".data))";return temp("str",code,plus(std::move(a.pre),b.pre),combine(std::move(a.owned),b.owned));}if(!is(op,{"==","!="}))fail("strings support +, == and !=");ty="bool";code="(strcmp("+a.cn+".data, "+b.cn+".data) "+op+" 0)";}
            else if(is(op,{"&&","||"})){
                if(ty!="bool")fail("logical operands must be bool");auto prev=temp("bool",a.cn,std::move(a.pre));S g=op=="&&"?prev.cn:"!"+prev.cn;append(prev.pre,release(a.owned));prev.pre.push_back("if ("+g+") {");append(prev.pre,indent(b.pre));prev.pre.push_back("    "+prev.cn+" = "+b.cn+";");append(prev.pre,indent(release(b.owned)));prev.pre.push_back("}");return prev;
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
            if(code.empty())code="("+a.cn+" "+op+" "+b.cn+")";return temp(ty,code,plus(std::move(a.pre),b.pre),combine(std::move(a.owned),b.owned));
    }
    bool convenience(const S& n){return is(n,{"len","sum","sort","clone","slice","input","assert","put","get","has","remove","await","try_await"});}
    S overload(const S& n,const std::vector<Expr>& args){
        if(is(n,{"await","try_await"})&&args.size()==1&&is(args[0].ty,{"task_u64","task_i64","task_f64","task_bool"}))return n+"_"+args[0].ty.substr(5);

        if(n=="input"){if(args.empty())return "input0";if(args.size()==1&&args[0].ty=="str")return "input_prompt";fail("input expects () or (str)");}
        if(n=="assert"){if(args.size()==1&&args[0].ty=="bool")return "assert0";if(args.size()==2&&args[0].ty=="bool"&&args[1].ty=="str")return "assert_msg";fail("assert expects (bool) or (bool, str)");}
        if(!args.empty()&&dictionary(args[0].ty)){
            S suffix=args[0].ty.substr(5);
            if(n=="len"&&args.size()==1)return "dict_len_"+suffix;
            if(n=="get"&&args.size()==2)return "dict_get_"+suffix;
            if(n=="get"&&args.size()==3)return "dict_get_or_"+suffix;
            if(n=="put"&&args.size()==3)return "dict_put_"+suffix;
            if(is(n,{"has","remove"})&&args.size()==2)return "dict_"+n+"_"+suffix;
        }
        if(n=="len"&&args.size()==1&&args[0].ty=="str")return "length";
        if(!args.empty()&&is(args[0].ty,{"u64s","f64s"})){
            S suffix=args[0].ty.substr(0,3);
            if(n=="len"&&args.size()==1)return "size_"+suffix;
            if(is(n,{"sum","sort","clone"})&&args.size()==1)return n+"_"+suffix;
            if(n=="slice"&&args.size()==3&&args[1].ty=="u64"&&args[2].ty=="u64")return "slice_"+suffix;
        }
        if(n=="slice"&&args.size()==3&&args[0].ty=="str"&&args[1].ty=="u64"&&args[2].ty=="u64")return "str_slice";
        fail("invalid arguments for "+n);
    }
    Expr expr(int min=1){
        Guard guard(*this);Tok token=take();S v=token.v;Expr a;
        if(v=="("){a=expr();expect(")");}
        else if(v=="["){
            if(in_task)fail("compute tasks cannot allocate arrays");
            if(t().v=="]")fail("empty array literal needs array_u64(0) or array_f64(0)");
            std::vector<Expr> elements;S ty;
            while(true){auto e=expr();if(ty.empty())ty=e.ty;require(is(ty,{"u64","f64"})&&e.ty==ty,location(t())+"array literal elements must have one numeric type");elements.push_back(std::move(e));if(accept("]"))break;expect(",");if(accept("]"))break;}
            a=temp(ty+"s","av_array_"+ty+"_overwrite(UINT64_C("+num(elements.size())+"))");
            for(size_t n=0;n<elements.size();++n){auto& e=elements[n];append(a.pre,e.pre);a.pre.push_back(a.cn+".data["+num(n)+"] = "+e.cn+";");append(a.pre,release(e.owned));}
            require(a.pre.size()<MAX_TOKENS,"array literal exceeds statement limit");
        }
        else if(v=="-"&&t().v=="9223372036854775808i64"){take();a={"i64","INT64_MIN",{}, {}};}
        else if(is(v,{"!","-","~"})){auto x=expr(11);if((v=="!"&&x.ty!="bool")||(v=="~"&&x.ty!="u64")||(v=="-"&&!is(x.ty,{"u64","f64","i64"})))fail("invalid unary operand");
            S code=v=="-"&&x.ty=="i64"?"av_ineg("+x.cn+")":"("+v+x.cn+")";a=temp(x.ty,code,std::move(x.pre),std::move(x.owned));}
        else if(is(v,{"true","false"}))a={"bool",v,{},{}};
        else if(v.front()=='"'){if(in_task)fail("compute tasks cannot access strings");a={"str","av_borrow("+cstr(decode(v))+")",{},{}};}
        else if(digit(v.front())){a.cn=literal(v,a.ty);}
        else if(records.count(v)&&!records.at(v).builtin){
            if(in_task)fail("compute tasks cannot construct structs");
            auto& r=records.at(v);expect("(");Lines values,pre;Values owned;
            for(size_t n=0;n<r.fields.size();++n){if(n)expect(",");auto x=expr();if(x.ty!=r.fields[n].ty)fail("struct field "+r.fields[n].name+" expects "+r.fields[n].ty);append(pre,x.pre);owned=combine(std::move(owned),x.owned);values.push_back(x.cn);}
            expect(")");a=temp(v,"av_make_"+v+"("+join(values,", ")+")",std::move(pre),std::move(owned));
        }
        else if(vars.count(v)){auto x=vars.at(v);a={x.ty,x.cn,{},{}};}
        else if(v=="spawn"&&!funcs.count(v)&&!externs.count(v)){
            if(in_task)fail("compute tasks cannot spawn tasks");
            expect("(");S worker=take().v;if(!funcs.count(worker)||!funcs.at(worker).task)fail("spawn requires a task function name");auto& f=funcs.at(worker);
            Lines args,pre;Values owned;
            for(auto& p:f.args){expect(",");auto x=expr();if(x.ty!=p.ty)fail("spawn argument type mismatch");append(pre,x.pre);owned=combine(std::move(owned),x.owned);args.push_back("{."+task_field(p.ty)+" = "+x.cn+"}");}
            expect(")");runtime_units.insert("av_task");
            S data=args.empty()?"NULL":"(av_task_value[]){"+join(args,", ")+"}";
            a=temp("task_"+f.result,"av_spawn(av_worker_"+worker+", "+data+", "+num(args.size())+")",std::move(pre),std::move(owned));
        }
        else if(funcs.count(v)||builtins.count(v)||externs.count(v)||convenience(v)){
            if(in_task&&(!funcs.count(v)||!funcs.at(v).task))fail("compute tasks may only call other task functions");
            Signature f;bool raw=builtins.count(v)>0,alias=!raw&&!externs.count(v)&&!funcs.count(v);if(raw){f=builtins.at(v);auto deps=builtin_units(v);runtime_units.insert(deps.begin(),deps.end());}else if(externs.count(v))f=externs.at(v);else if(!alias){auto& x=funcs.at(v);f={ {},x.result,"avg_"+v};for(auto& p:x.args)f.args.push_back(p.ty);}
            expect("(");std::vector<Expr> args;if(!accept(")"))while(true){args.push_back(expr());if(accept(")"))break;expect(",");}
            if(alias){S n=overload(v,args);raw=true;
                if(v=="input")f=n=="input0"?Signature{{},"str","av_input0"}:Signature{{"str"},"str","av_input"};
                else if(v=="assert")f=n=="assert0"?Signature{{"bool"},"void","av_assert0"}:Signature{{"bool","str"},"void","av_assert"};
                else{f=builtins.at(n);auto deps=builtin_units(n);runtime_units.insert(deps.begin(),deps.end());}
            }
            if(v=="print"&&args.size()!=1){
                Lines pre;Values owned;
                for(auto& x:args){if(!is(x.ty,{"str","u64","f64","bool","i64"}))fail("print expects scalar values");append(pre,x.pre);owned=combine(std::move(owned),x.owned);}
                for(size_t n=0;n<args.size();++n){auto& x=args[n];if(n)pre.push_back("av_write(\" \");");pre.push_back(S("av_write")+(x.ty=="str"?"":"_"+x.ty)+"("+x.cn+(x.ty=="str"?".data":"")+");");}
                a=temp("void","av_write(\"\\n\")",std::move(pre),std::move(owned));
            }else {
            if(v=="print"&&args.size()==1&&is(args[0].ty,{"str","u64","f64","bool","i64"})){f.args={args[0].ty};f.cn=args[0].ty=="str"?"av_print":"av_print_"+args[0].ty;}
            Lines actual,values,pre;Values owned;for(auto& x:args){actual.push_back(x.ty);values.push_back(x.cn+(raw&&x.ty=="str"?".data":""));append(pre,x.pre);owned=combine(std::move(owned),x.owned);}
            if(actual!=f.args)fail(v+" expects ("+join(f.args,", ")+")");S code=f.cn+"("+join(values,", ")+")";
            if(raw&&f.result=="str")code=(is(v,{"arg","env"})?"av_borrow(":"av_take_str(")+code+")";
            a=temp(f.result,code,std::move(pre),std::move(owned));
            if(is(f.cn,{"av_size_u64","av_size_f64"})&&args.size()==1&&args[0].pre.empty()&&immutable_array(args[0].cn))
                a.length_of=args[0].cn;
            }
        }else throw Error(location(token)+"unknown expression "+v);
        while(t().v=="["||t().v=="."){
            if(accept(".")){
                S n=take().v;
                if(accept("(")){
                    S method=method_symbol(a.ty,n);if(in_task||!funcs.count(method))fail("unknown method "+n+" on "+a.ty);
                    auto& f=funcs.at(method);require(!f.args.empty()&&f.args[0].ty==a.ty,"invalid method receiver");
                    Lines values{a.cn},pre=std::move(a.pre);Values owned=std::move(a.owned);size_t pos=1;
                    if(!accept(")"))while(true){auto x=expr();if(pos>=f.args.size()||x.ty!=f.args[pos].ty)fail("method argument type mismatch");++pos;append(pre,x.pre);owned=combine(std::move(owned),x.owned);values.push_back(x.cn);if(accept(")"))break;expect(",");}
                    if(pos!=f.args.size())fail("method argument count mismatch");
                    a=temp(f.result,"avg_"+method+"("+join(values,", ")+")",std::move(pre),std::move(owned));continue;
                }
                auto f=field(a.ty,n);S code=a.cn+"."+field_name(a.ty,n);if(owns(f.ty))code="av_retain_"+f.ty+"("+code+")";a=temp(f.ty,code,std::move(a.pre),std::move(a.owned));continue;
            }
            expect("[");auto ix=expr();expect("]");
            if(dictionary(a.ty)){
                if(ix.ty!="str")fail("dictionary key must be str");runtime_units.insert("av_dict");S ty=a.ty.substr(5),code="av_dict_get_"+ty+"("+a.cn+", "+ix.cn+".data)";if(ty=="str")code="av_take_str("+code+")";
                a=temp(ty,code,plus(std::move(a.pre),ix.pre),combine(std::move(a.owned),ix.owned));continue;
            }
            if(!is(a.ty,{"u64s","f64s"})||ix.ty!="u64")fail("numeric array and u64 index required");S ty=a.ty.substr(0,a.ty.size()-1);S code=ix.pre.empty()&&index_proven(a.cn,ix.cn)?a.cn+".data["+ix.cn+"]":"av_get_"+ty+"("+a.cn+", "+ix.cn+")";a=temp(ty,code,plus(std::move(a.pre),ix.pre),combine(std::move(a.owned),ix.owned));}
        while(precedence(t().v)>=min){
            S op=take().v;auto b=expr(precedence(op)+1);a=binary(std::move(a),op,std::move(b));
        }return a;
    }
    S generate(const S& wrappers){
        if(std::any_of(ts.begin(),ts.end(),[](const Tok& t){return t.v=="struct";}))while(t().v!="<eof>"){
            if(t().v=="struct"){S n;auto r=record_decl(n);require(!ctypes.count(n),"duplicate struct "+n);require(record_order.size()<128,"struct declaration limit (128) exceeded");ctypes[n]="av_record_"+n;records.emplace(n,std::move(r));record_order.push_back(n);}
            else{if(!accept("task"))expect("fn");while(t().v!="{")take();skip_body();}
        }
        i=0;while(t().v!="<eof>"){
            if(t().v=="struct"){expect("struct");take();skip_body();continue;}
            auto f=signature();require(!funcs.count(f.name)&&!externs.count(f.name),"duplicate function "+f.name);order.push_back(f.name);funcs.emplace(f.name,std::move(f));skip_body();
        }
        i=0;require(!funcs.empty(),"expected a function");while(t().v!="<eof>"){
            if(t().v=="struct"){expect("struct");take();skip_body();continue;}
            auto f=signature();result=f.result;in_task=f.task;vars.clear();scopes.clear();loops.clear();proven_indices.clear();for(auto& p:f.args)vars[p.name]={p.ty,"v_"+p.name,false};auto b=block();if(result!="void"&&!b.second)fail("function "+f.name+" may finish without returning");
            f.body={"av_fast_enter();"};append(f.body,b.first);if(!b.second)f.body.push_back("av_fast_leave();");funcs.at(f.name).body=std::move(f.body);
        }
        Lines l={"/* Generated Aevrix C11. Runtime must be included. */","#include \"av_runtime.h\"",wrappers};
        append(l,record_definitions());for(auto& n:order)l.push_back(funcs.at(n).signature(ctypes)+";");for(auto& n:order){auto& f=funcs.at(n);if(f.task){Lines args;for(size_t k=0;k<f.args.size();++k)args.push_back("a["+num(k)+"]."+task_field(f.args[k].ty));l.push_back("static av_task_value av_worker_"+n+"(const av_task_value *a) { return (av_task_value){."+task_field(f.result)+" = avg_"+n+"("+join(args,", ")+")}; }");}}
        for(auto& n:order){auto& f=funcs.at(n);l.push_back(f.signature(ctypes)+" {");append(l,indent(f.body));l.push_back("}");}
        require(funcs.count("main"),"standalone program requires fn main() -> u64 or void");auto& main=funcs.at("main");require(main.args.empty()&&is(main.result,{"u64","void"}),"standalone program requires fn main() -> u64 or void");
        append(l,{"int main(int argc, char **argv) {","    av_init(argc, argv);"});if(main.result=="void")append(l,{"    avg_main();","    return 0;"});else append(l,{"    uint64_t result = avg_main();","    return result <= 255 ? (int)result : 255;"});l.push_back("}");return join(l,"\n")+"\n";
    }
};
}
