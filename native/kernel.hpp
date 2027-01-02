#pragma once
#include "general.hpp"
#include "worker_pool.hpp"
namespace av {
struct Node{S op,ty,value;bool vec=false,red=false;std::vector<size_t> args;};
struct Kernel{S name,result;std::vector<Param> args;std::vector<Node> nodes;size_t root=0;};
struct KernelParser:ParserBase{
    Kernel k;std::map<S,size_t> vars,intern,earlier;
    const std::vector<Kernel>* parsed=nullptr;size_t prior_nodes=0;
    explicit KernelParser(const std::vector<Tok>& t):ParserBase(t){}
    S name(){auto t=take();if(!ident(t.v)||is(t.v,{"import","kernel","let","return","u64","f64","bool","true","false","sum","count","select"}))throw Error(location(t)+"invalid identifier "+t.v);return t.v;}
    std::pair<S,bool> typ(){S t=take().v;if(!is(t,{"u64","f64","bool"}))fail("expected u64, f64 or bool");bool v=accept("[");if(v)expect("]");return {t,v};}
    size_t add(S op,S ty,bool vec,std::vector<size_t> a={},S val="",bool red=false){
        S key=op+":"+ty+":"+num(vec)+":"+val+":"+num(red);for(auto n:a)key+=":"+num(n);
        auto it=intern.find(key);if(it!=intern.end())return it->second;
        require(k.nodes.size()<MAX_TOKENS-prior_nodes,"expanded kernel graph exceeds node limit");
        size_t n=k.nodes.size();k.nodes.push_back({op,ty,val,vec,red,std::move(a)});intern.emplace(std::move(key),n);return n;
    }
    // Element-wise calls to previously declared maps expand into the current
    // typed DAG. No separate call, output buffer, or intermediate traversal.
    // Scalars stay scalar and vector parameters require vector arguments.
    size_t compose(const S& name){
        const auto& callee=parsed->at(earlier.at(name));
        if(!callee.nodes[callee.root].vec)fail("kernel composition requires a vector-returning map: "+name);
        expect("(");std::vector<size_t> args;
        if(!accept(")"))while(true){
            auto id=expr();size_t i=args.size();
            if(i>=callee.args.size())fail("too many arguments for map "+name);
            const auto& arg=k.nodes[id];const auto& param=callee.args[i];
            if(arg.ty!=param.ty||arg.vec!=param.vec||arg.red)fail("map argument type/shape mismatch for "+name);
            args.push_back(id);if(accept(")"))break;expect(",");
        }
        if(args.size()!=callee.args.size())fail("map argument count mismatch for "+name);
        std::map<size_t,size_t> memo;
        std::function<size_t(size_t,size_t)> expand=[&](size_t id,size_t depth)->size_t{
            require(depth<512,"composed map exceeds nesting limit");
            if(auto it=memo.find(id);it!=memo.end())return it->second;
            const auto& n=callee.nodes[id];size_t out;
            if(n.op=="param")out=args.at(std::stoul(n.value));
            else{
                std::vector<size_t> operands;for(auto x:n.args)operands.push_back(expand(x,depth+1));
                out=add(n.op,n.ty,n.vec,std::move(operands),n.value,n.red);
            }
            memo[id]=out;return out;
        };
        return expand(callee.root,0);
    }
    size_t expr(int min=1){
        Guard guard(*this);S v=take().v;size_t a;
        if(v=="("){a=expr();expect(")");}
        else if(is(v,{"!","-","~"})){size_t x=expr(11);Node n=k.nodes[x];if((v=="!"&&n.ty!="bool")||(v=="~"&&n.ty!="u64")||(v=="-"&&!is(n.ty,{"u64","f64"})))fail("invalid unary operand");a=add("unary"+v,n.ty,n.vec,{x},"",n.red);}
        else if(is(v,{"true","false"}))a=add("literal","bool",false,{},v);
        else if(digit(v[0])){S ty;S value=literal(v,ty);require(ty!="i64","signed literals are not supported in kernels");a=add("literal",ty,false,{},value);}
        else if(is(v,{"sum","count","select"})){
            expect("(");std::vector<size_t> args={expr()};while(accept(","))args.push_back(expr());expect(")");Node n=k.nodes[args[0]];
            if(v!="select"){
                if(args.size()!=1||!n.vec||n.red)fail(v+" requires one non-reduced vector");
                if(v=="sum"&&!is(n.ty,{"u64","f64"}))fail("sum requires numeric vector");if(v=="count"&&n.ty!="bool")fail("count requires bool vector");
                a=add(v,v=="sum"?n.ty:"u64",false,args,"",true);
            }else{
                if(args.size()!=3||n.ty!="bool"||k.nodes[args[1]].ty!=k.nodes[args[2]].ty)fail("select requires (bool, T, T)");
                bool vec=false,red=false;for(auto id:args){vec|=k.nodes[id].vec;red|=k.nodes[id].red;}if(vec&&red)fail("cannot broadcast a reduction into a vector");a=add(v,k.nodes[args[1]].ty,vec,args,"",red);
            }
        }else if(vars.count(v))a=vars.at(v);else if(earlier.count(v)&&t().v=="(")a=compose(v);else fail("unknown expression "+v);
        while(precedence(t().v)>=min){
            S op=take().v;size_t b=expr(precedence(op)+1);Node x=k.nodes[a],y=k.nodes[b];if(x.ty!=y.ty)fail("operand types must match (no implicit casts)");S ty=x.ty;
            if(is(op,{"&&","||"})){if(ty!="bool")fail("logical operands must be bool");}
            else if(is(op,{"&","|","^","<<",">>"})){if(ty!="u64")fail("bitwise operators require u64");}
            else if(is(op,{"==","!=","<","<=",">",">="})){if(ty=="bool"&&!is(op,{"==","!="}))fail("bool only supports equality");ty="bool";}
            else{if(!is(ty,{"u64","f64"}))fail("arithmetic operands must be numeric");if(op=="/"&&ty!="f64")fail("division currently supports f64 only");if(op=="%")fail("remainder not supported");}
            bool vec=x.vec||y.vec,red=x.red||y.red;if(vec&&red)fail("cannot broadcast a reduction into a vector");a=add(op,ty,vec,{a,b},"",red);
        }return a;
    }
    std::vector<Kernel> parse(){
        std::vector<Kernel> result;std::set<S> seen;parsed=&result;earlier.clear();prior_nodes=0;
        while(t().v!="<eof>"){expect("kernel");k=Kernel{};k.name=name();if(!seen.insert(k.name).second)fail("duplicate kernel "+k.name);vars.clear();intern.clear();expect("(");
            if(!accept(")"))while(true){S n=name();expect(":");auto [ty,vec]=typ();if(vars.count(n))fail("duplicate parameter "+n);vars[n]=add("param",ty,vec,{},num(k.args.size()));k.args.push_back({n,ty,vec});if(accept(")"))break;expect(",");}
            expect("->");auto [ty,vec]=typ();k.result=ty;if(accept("=>")){k.root=expr();if(!accept(";")&&t().v!="<eof>"&&t().source==ts.at(i-1).source&&t().line<=ts.at(i-1).line)fail("expected newline or semicolon after kernel expression");}else{expect("{");while(accept("let")){S n=name();if(vars.count(n))fail("duplicate binding "+n);expect("=");auto e=expr();expect(";");vars[n]=e;}expect("return");k.root=expr();expect(";");expect("}");}
            auto& e=k.nodes[k.root];if(e.vec!=vec||e.ty!=ty)fail("return must match "+ty+(vec?"[]":" scalar"));earlier.emplace(k.name,result.size());prior_nodes+=k.nodes.size();result.push_back(std::move(k));}
        parsed=nullptr;require(!result.empty(),"expected at least one kernel");return result;
    }
};
using Subs=std::map<size_t,S>;
inline S ktype(const S& t){return types.at(t);}
inline bool mapresult(const Kernel& k){return k.nodes[k.root].vec;}
// Fold additive u64 reductions into one rolling accumulator. Modular
// arithmetic is associative; floating-point reductions are never rewritten.
inline void optimize_additive_reductions(Kernel& k){
    if(k.result!="u64"||mapresult(k)||k.nodes[k.root].op!="+"||
       std::any_of(k.nodes.begin(),k.nodes.end(),[](const Node& n){return n.ty=="f64";}))return;
    std::vector<size_t> inputs;std::set<size_t> sums;
    std::function<bool(size_t,size_t)> collect=[&](size_t id,size_t depth){
        if(depth>=512)return false;
        const Node& n=k.nodes[id];
        if(n.op=="+"&&n.ty=="u64"&&!n.vec&&n.red)return collect(n.args[0],depth+1)&&collect(n.args[1],depth+1);
        if(n.op!="sum"||n.ty!="u64"||!sums.insert(id).second)return false;
        inputs.push_back(n.args[0]);return true;
    };
    if(!collect(k.root,0)||inputs.size()<2||inputs.size()+k.nodes.size()>MAX_TOKENS)return;
    while(inputs.size()>1){
        std::vector<size_t> combined;
        for(size_t i=0;i<inputs.size();i+=2){
            if(i+1==inputs.size()){combined.push_back(inputs[i]);continue;}
            combined.push_back(k.nodes.size());k.nodes.push_back({"+" ,"u64","",true,false,{inputs[i],inputs[i+1]}});
        }
        inputs=std::move(combined);
    }
    k.root=k.nodes.size();k.nodes.push_back({"sum","u64","",false,true,{inputs[0]}});
}
inline S paramdecl(const Kernel& k){Lines p;for(size_t i=0;i<k.args.size();i++){auto& x=k.args[i];if(x.vec)append(p,{"const "+ktype(x.ty)+" *p"+num(i),"size_t n"+num(i)});else p.push_back(ktype(x.ty)+" p"+num(i));}p.push_back(ktype(k.result)+" *out");if(mapresult(k))p.push_back("size_t nout");return join(p,", ");}
inline S emit_expr(const Kernel& k,size_t id,const Subs& subs,Subs& memo,size_t depth=0){
    require(depth<512,"kernel expression nesting exceeds limit");if(subs.count(id))return subs.at(id);if(memo.count(id))return memo.at(id);auto& n=k.nodes[id];S out;
    if(n.op=="param")out="p"+n.value+(n.vec?"[i]":"");else if(n.op=="literal")out=n.value;
    else{
        Lines a;size_t total=0;for(auto j:n.args){a.push_back(emit_expr(k,j,subs,memo,depth+1));total+=a.back().size();require(total<MAX_EXPR,"expanded kernel expression exceeds compiler limit");}
        if(n.op=="select")out="("+a[0]+" ? "+a[1]+" : "+a[2]+")";else if(n.op.rfind("unary",0)==0)out="("+n.op.substr(5)+a[0]+")";
        else if(is(n.op,{"<<",">>"}))out="("+a[0]+" "+n.op+" ("+a[1]+" & UINT64_C(63)))";
        else{require(a.size()==2,"invalid unreduced expression");out="("+a[0]+" "+n.op+" "+a[1]+")";}
    }require(out.size()<MAX_EXPR,"expanded kernel expression exceeds compiler limit");memo[id]=out;return out;
}
inline S emit_expr(const Kernel& k,size_t id,const Subs& subs){Subs memo;return emit_expr(k,id,subs,memo);}
inline Subs reductions(const Kernel& k){
    Subs r;std::set<size_t> seen;std::function<void(size_t,size_t)> visit=[&](size_t i,size_t d){require(d<512,"kernel expression nesting exceeds limit");if(!seen.insert(i).second)return;auto& n=k.nodes[i];if(is(n.op,{"sum","count"})){r[i]="r"+num(r.size());return;}for(auto x:n.args)visit(x,d+1);};visit(k.root,0);return r;
}
inline Lines iteration(const Kernel& k,const Subs& reds,bool map){
    std::map<size_t,size_t> count;std::set<size_t> seen;std::vector<size_t> order;
    std::function<void(size_t,size_t)> visit=[&](size_t id,size_t d){require(d<512,"kernel expression nesting exceeds limit");count[id]++;if(!seen.insert(id).second)return;auto& x=k.nodes[id];size_t n=is(x.op,{"select","&&","||"})?std::min<size_t>(1,x.args.size()):x.args.size();for(size_t i=0;i<n;++i)visit(x.args[i],d+1);order.push_back(id);};
    if(map)visit(k.root,0);else for(auto& [id,n]:reds)visit(k.nodes[id].args[0],0);
    Lines code;Subs sub=reds;
    for(auto id:order){auto& x=k.nodes[id];if(count[id]>1&&!is(x.op,{"literal","param"})){S name="v"+num(sub.size()-reds.size());code.push_back(ktype(x.ty)+" "+name+" = "+emit_expr(k,id,sub)+";");sub[id]=name;}}
    if(map)code.push_back("out[i] = "+emit_expr(k,k.root,sub)+";");
    else for(auto& [id,n]:reds)code.push_back(n+" += "+emit_expr(k,k.nodes[id].args[0],sub)+";");
    return code;
}
// Strict floating-point dot reductions keep the addition order intact. Two
// independent products can be scheduled together without allowing reassociation.
inline Lines kernel_loop(const Kernel& k,const Subs& reds,bool map,bool relaxed,const S& len){
    Lines out;
    if(!map&&!relaxed&&reds.size()==1){
        auto [id,r]=*reds.begin();auto& red=k.nodes[id];
        auto& expr=k.nodes[red.args[0]];
        if(red.ty=="f64"&&expr.op=="*"&&expr.vec&&expr.args.size()==2&&
           std::all_of(expr.args.begin(),expr.args.end(),[&](size_t a){return k.nodes[a].op=="param"&&k.nodes[a].vec;})){
            S x="p"+k.nodes[expr.args[0]].value,y="p"+k.nodes[expr.args[1]].value;
            append(out,{"size_t i=0;","for (; "+len+"-i >= 2; i+=2) {",
                "    double p_first = "+x+"[i] * "+y+"[i];",
                "    double p_second = "+x+"[i+1] * "+y+"[i+1];",
                "    "+r+" += p_first;","    "+r+" += p_second;","}",
                "for (; i<"+len+"; ++i) {"});
            append(out,indent(iteration(k,reds,map)));out.push_back("}");return out;
        }
    }
    out.push_back("for (size_t i=0; i<"+len+"; ++i) {");append(out,indent(iteration(k,reds,map)));out.push_back("}");
    return out;
}
inline S ir_symbol(const Kernel& k){return "av_ir_leaf_"+k.name;}
inline S ir_declaration(const Kernel& k,const Subs& reds,bool map){
    Lines a;
    for(size_t i=0;i<k.args.size();++i){auto& p=k.args[i];a.push_back(p.vec?"const "+ktype(p.ty)+" *":p.ty=="bool"?"uint64_t":ktype(p.ty));}
    a.push_back("size_t");if(map)a.push_back(ktype(k.result)+" *");
    else for(auto& [id,r]:reds)a.push_back(ktype(k.nodes[id].ty)+" *");
    return "extern void "+ir_symbol(k)+"("+join(a,", ")+");";
}
inline S ir_call(const Kernel& k,const Subs& reds,bool map,const S& len){
    Lines a;for(size_t i=0;i<k.args.size();++i)a.push_back("p"+num(i));a.push_back(len);
    if(map)a.push_back("out");else for(auto& [id,r]:reds)a.push_back("&"+r);
    return ir_symbol(k)+"("+join(a,", ")+");";
}
// Only count reachable element operations, not unused declarations or the
// scalar expression combining reduction results. Cheap unsigned folds are
// frequently memory-bandwidth/dispatch limited, so keep their established
// full-cap threshold. Compound folds and maps can use intermediate batches.
inline bool adaptive_workers(const Kernel& k,const Subs& reds,bool map){
    if(map)return true;
    for(const auto& r:reds)if(k.nodes[r.first].ty=="f64")return true;
    std::set<size_t> seen;std::vector<size_t> pending{k.root};unsigned work=0;
    while(!pending.empty()){
        size_t id=pending.back();pending.pop_back();if(!seen.insert(id).second)continue;
        const auto& n=k.nodes[id];
        if(n.vec&&n.op!="param"&&n.op!="literal"&&!n.red)++work;
        for(auto arg:n.args)pending.push_back(arg);
    }
    return work>=4;
}
inline std::pair<S,S> generate_kernels(const std::vector<Kernel>& kernels,unsigned threads,bool relaxed,bool llvm=false){
    require(threads>=1&&threads<=32,"threads must be 1..32");uint64_t hash=1469598103934665603ull;for(auto& k:kernels)for(unsigned char c:k.name){hash^=c;hash*=1099511628211ull;}
    S guard="AEVRIX_API_"+std::to_string(hash);Lines status={"#ifndef AEVRIX_STATUS_DEFINED","#define AEVRIX_STATUS_DEFINED","enum { AV_OK = 0, AV_NULL = 1, AV_LENGTH = 2, AV_OVERLAP = 3, AV_RANGE = 4 };","#endif"};
    Lines header={"/* Generated by Aevrix native compiler. */","#ifndef "+guard,"#define "+guard,"#include <stddef.h>","#include <stdint.h>","#include <stdbool.h>","#ifdef __cplusplus","extern \"C\" {","#endif"};append(header,status);
    Lines code={"/* Aevrix native compiler C11 backend. */","#include <stddef.h>","#include <stdint.h>","#include <stdbool.h>"};append(code,status);
    if(llvm)append(code,{"#ifdef _WIN32","#define AV_PUBLIC_KERNEL __declspec(dllexport)","#else","#define AV_PUBLIC_KERNEL","#endif"});
    if(threads>1)append(code,{"#ifdef _WIN32","#define WIN32_LEAN_AND_MEAN","#include <windows.h>",
        "#define AV_MIN_WORKER_ROWS 65536u","#elif defined(__APPLE__)","#include <dispatch/dispatch.h>","#define AV_MIN_WORKER_ROWS 65536u",
        "#else","#include <pthread.h>","typedef pthread_t av_thread;","#define AV_MIN_WORKER_ROWS 262144u","#endif","#include <stdlib.h>"});
    if(threads>1&&std::any_of(kernels.begin(),kernels.end(),[&](const Kernel& k){
        auto r=reductions(k);return mapresult(k)||(!r.empty()&&std::all_of(r.begin(),r.end(),[&](const auto& pair){auto t=k.nodes[pair.first].ty;return t=="u64"||(t=="f64"&&relaxed);}));
    }))code.push_back(linux_worker_pool(threads));
    if(std::any_of(kernels.begin(),kernels.end(),mapresult))append(code,{"static bool av_ranges_overlap(const void *p,size_t a,const void *q,size_t b) {","    if(!a||!b) return false;","    uintptr_t x=(uintptr_t)p,y=(uintptr_t)q;","    return x<=y ? y-x<a : x-y<b;","}"});
    for(auto& k:kernels){
        S sig="int av_"+k.name+"("+paramdecl(k)+")";header.push_back(sig+";");auto reds=reductions(k);bool map=mapresult(k);std::vector<size_t> vs;for(size_t i=0;i<k.args.size();i++)if(k.args[i].vec)vs.push_back(i);
        bool direct=llvm&&(map||!reds.empty());if(direct)code.push_back(ir_declaration(k,reds,map));
        bool parallel=threads>1&&(map||(!reds.empty()&&std::all_of(reds.begin(),reds.end(),[&](auto& r){auto t=k.nodes[r.first].ty;return t=="u64"||(t=="f64"&&relaxed);})));
        S job="avjob_"+k.name,worker="avworker_"+k.name,n=vs.empty()?"0":"n"+num(vs[0]);
        bool needs_worker=map||parallel;
        if(needs_worker){
            code.push_back("typedef struct "+job+" {");for(size_t i=0;i<k.args.size();i++){auto& p=k.args[i];code.push_back("    "+S(p.vec?"const ":"")+ktype(p.ty)+(p.vec?" *":" ")+"p"+num(i)+";");}
            code.push_back("    size_t len;");if(map)code.push_back("    "+ktype(k.result)+" *out;");else for(auto& [id,r]:reds)code.push_back("    "+ktype(k.nodes[id].ty)+" "+r+";");
            append(code,{"} "+job+";","static void *"+worker+"(void *raw) {","    "+job+" *j=raw;"});
            for(size_t i=0;i<k.args.size();i++){auto& p=k.args[i];code.push_back("    "+S(p.vec?"const ":"")+ktype(p.ty)+(p.vec?" *":" ")+"p"+num(i)+"=j->p"+num(i)+";");}
            if(map)code.push_back("    "+ktype(k.result)+" *restrict out=j->out;");else for(auto& [id,r]:reds)code.push_back("    "+ktype(k.nodes[id].ty)+" "+r+" = 0;");
            if(direct)code.push_back("    "+ir_call(k,reds,map,"j->len"));else append(code,indent(kernel_loop(k,reds,map,relaxed,"j->len")));
            if(!map)for(auto& [id,r]:reds)code.push_back("    j->"+r+" = "+r+";");
            append(code,{"    return NULL;","}"});if(parallel)append(code,{"#ifdef _WIN32",
                "static VOID CALLBACK "+worker+"_win(PTP_CALLBACK_INSTANCE instance, PVOID raw, PTP_WORK work) { (void)instance; (void)work; "+worker+"(raw); }",
                "#elif defined(__APPLE__)",
                "static void "+worker+"_apple(void *raw, size_t index) { "+worker+"(&(("+job+" *)raw)[index]); }","#endif"});
        }
        code.push_back((llvm?"AV_PUBLIC_KERNEL ":"")+sig+" {");
        if(map)append(code,{"    if (nout != "+n+") return AV_LENGTH;","    if (nout && !out) return AV_NULL;","    if (nout > SIZE_MAX/sizeof(*out)) return AV_RANGE;"});else code.push_back("    if (!out) return AV_NULL;");
        for(size_t i:vs){S idx=num(i),ni="n"+idx,pi="p"+idx;if(i!=vs[0])code.push_back("    if ("+ni+" != "+n+") return AV_LENGTH;");
            append(code,{"    if ("+ni+" && !"+pi+") return AV_NULL;","    if ("+ni+" > SIZE_MAX/sizeof(*"+pi+")) return AV_RANGE;"});if(map)code.push_back("    if (av_ranges_overlap(out,nout*sizeof(*out),"+pi+","+ni+"*sizeof(*"+pi+"))) return AV_OVERLAP;");}
        if(map)code.push_back("    if (!nout) return AV_OK;");else for(auto& [id,r]:reds)code.push_back("    "+ktype(k.nodes[id].ty)+" "+r+" = 0;");
        auto populate=[&](S dest,bool offset,S pad){for(size_t i=0;i<k.args.size();i++)code.push_back(pad+dest+".p"+num(i)+"=p"+num(i)+(k.args[i].vec&&offset?" + offset":"")+";");if(map)code.push_back(pad+dest+".out=out"+(offset?" + offset":"")+";");};
        if(parallel){
            S th=num(threads),active=threads<=4?th:"active";
            if(threads<=4)code.push_back("    if ("+n+" >= "+th+"u * AV_MIN_WORKER_ROWS) {");
            else append(code,{"    size_t active="+n+"/AV_MIN_WORKER_ROWS;","    if(active>"+th+"u) active="+th+"u;","    if (active >= "+num(adaptive_workers(k,reds,map)?4u:threads)+"u) {"});
            append(code,{"        "+job+" jobs["+th+"];",
                "        size_t base="+n+"/"+active+",rem="+n+"%"+active+",offset=0;",
                "        for(size_t j=0;j<"+active+";++j) {",map?"            size_t end=(j+1)*base+((j+1)<rem?(j+1):rem);":"            jobs[j].len=base+(j<rem);"});
            if(map)append(code,{"#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))",
                                "            const size_t cache_line_bytes=128u;",
                                "#else","            const size_t cache_line_bytes=64u;","#endif",
                                "            if(j+1<"+active+(threads<=4?"u":"")+"){size_t line=cache_line_bytes/sizeof(*out);size_t bias=((uintptr_t)out/sizeof(*out))&(line-1);end-=(bias+end)&(line-1);}",
                                "            jobs[j].len=end-offset;"});
            populate("jobs[j]",true,"            ");
            append(code,{"            offset+=jobs[j].len;","        }",
                "#if defined(__APPLE__)",
                "        dispatch_apply_f("+active+", dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), jobs, "+worker+"_apple);",
                "#elif defined(_WIN32)",
                "        PTP_WORK work["+th+"]={NULL};",
                "        for(size_t j=1;j<"+active+";++j) {",
                "            work[j]=CreateThreadpoolWork("+worker+"_win,&jobs[j],NULL);",
                "            if(work[j]) SubmitThreadpoolWork(work[j]); else "+worker+"(&jobs[j]);",
                "        }","        "+worker+"(&jobs[0]);",
                "        for(size_t j=1;j<"+active+";++j) if(work[j]) { WaitForThreadpoolWorkCallbacks(work[j],FALSE); CloseThreadpoolWork(work[j]); }",
                "#else",
                "#if defined(__linux__)","        if(!av_pool_run("+worker+",jobs,sizeof("+job+")"+(threads<=4?"":",active")+")) {","#endif",
                "        av_thread tids["+th+"];","        bool started["+th+"]={false};",
                "        for(size_t j=1;j<"+active+";++j) {",
                "            if(pthread_create(&tids[j],NULL,"+worker+",&jobs[j])==0) started[j]=true; else "+worker+"(&jobs[j]);",
                "        }","        "+worker+"(&jobs[0]);",
                "        for(size_t j=0;j<"+active+";++j) {",
                "            if(started[j] && pthread_join(tids[j],NULL)!=0) abort();"});
            append(code,{"        }","#if defined(__linux__)","        }","#endif","#endif"});
            if(!map){
                code.push_back("        for(size_t j=0;j<"+active+";++j) {");
                for(auto& [id,r]:reds)code.push_back("            "+r+" += jobs[j]."+r+";");
                append(code,{"        }","    } else {"});
            }else append(code,{"        return AV_OK;","    }"});
        }
        if(map){code.push_back("    "+job+" one;");code.push_back("    one.len=nout;");populate("one",false,"    ");code.push_back("    "+worker+"(&one);");}
        else if(!reds.empty()){S pad=parallel?"        ":"    ";if(direct)code.push_back(pad+ir_call(k,reds,false,n));else for(auto& line:kernel_loop(k,reds,false,relaxed,n))code.push_back(pad+line);if(parallel)code.push_back("    }");}
        if(!map)code.push_back("    *out = "+emit_expr(k,k.root,reds)+";");append(code,{"    return AV_OK;","}"});
        size_t bytes=0;for(auto& line:code)bytes+=line.size()+1;require(bytes<=MAX_C,"generated C exceeds 16 MiB");
    }
    append(header,{"#ifdef __cplusplus","}","#endif","#endif"});return {join(code,"\n")+"\n",join(header,"\n")+"\n"};
}
inline S attach(General& g,const std::vector<Kernel>& kernels){Lines wrappers;for(auto& k:kernels){
    require(!reserved(k.name)&&!g.externs.count(k.name),"conflicting kernel name "+k.name);Lines params,decl,call,checks;size_t first=k.args.size();for(size_t i=0;i<k.args.size();i++){auto& p=k.args[i];require(!(p.vec&&p.ty=="bool"),"bool arrays not supported in general program kernel calls");S ty=p.ty+(p.vec?"s":""),a="a"+num(i);params.push_back(ty);decl.push_back(types.at(ty)+" "+a);if(p.vec){append(call,{a+".data",a+".len"});if(first==k.args.size())first=i;else checks.push_back("if ("+a+".len!=a"+num(first)+".len) av_fail(\"kernel argument mismatch\");");}else call.push_back(a);}
    S result=k.result,name="avw_"+k.name,init;
    if(mapresult(k)){require(result!="bool","bool array result not supported in general programs");result+="s";init=join(checks," ")+" "+types.at(result)+" result=av_array_"+k.result+"_overwrite(a"+num(first)+".len);";append(call,{"result.data","result.len"});}
    else{init=types.at(result)+" result;";call.push_back("&result");}
    g.externs[k.name]={params,result,name};wrappers.push_back("static "+types.at(result)+" "+name+"("+(decl.empty()?"void":join(decl,", "))+") { "+init+" if (av_"+k.name+"("+join(call,", ")+") != 0) av_fail(\"kernel argument mismatch\"); return result; }");
}return join(wrappers,"\n");}
}
