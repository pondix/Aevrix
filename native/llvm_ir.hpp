#pragma once
#include "kernel.hpp"
#include <cstring>
#include <cstdlib>
#include <iomanip>
namespace av {
// Typed LLVM IR, independent of the C expression emitter. The checked public
// ABI and synchronous scheduling stay in kernel.hpp; leaves have no public ABI.
// Keep established x86-64 IR unchanged while tuning ARM64. The host-only
// direct LLVM backend emits checked array leaves for its own architecture.
#if defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
inline const S ir_gep="getelementptr inbounds ",ir_index_add="add nuw i64 ",
    ir_input_ptr="ptr nocapture readonly",ir_output_ptr="ptr noalias nocapture writeonly";
#else
inline const S ir_gep="getelementptr ",ir_index_add="add i64 ",
    ir_input_ptr="ptr readonly",ir_output_ptr="ptr noalias";
#endif
inline S llvm_type(const S& t){return t=="u64"?"i64":t=="f64"?"double":"i1";}
inline S llvm_memtype(const S& t){return t=="bool"?"i8":llvm_type(t);}
inline S ir_type(const S& t,unsigned width){S ty=llvm_type(t);return width==1?ty:"<"+num(width)+" x "+ty+">";}
inline S ir_mem_type(const S& t,unsigned width){S ty=llvm_memtype(t);return width==1?ty:"<"+num(width)+" x "+ty+">";}
inline S ir_literal(const Node& n){
    if(n.ty=="bool")return n.value=="true"?"true":"false";
    if(n.ty=="u64"){require(n.value.rfind("UINT64_C(",0)==0&&n.value.back()==')',"invalid LLVM integer literal");return n.value.substr(9,n.value.size()-10);}
    char* end=nullptr;double x=std::strtod(n.value.c_str(),&end);
    require(end==n.value.c_str()+n.value.size(),"invalid LLVM floating literal");
    uint64_t bits=0;static_assert(sizeof(x)==sizeof(bits),"f64 width");std::memcpy(&bits,&x,sizeof(bits));
    std::ostringstream s;s<<"0x"<<std::uppercase<<std::hex<<std::setfill('0')<<std::setw(16)<<bits;return s.str();
}
inline S ir_splat_constant(const S& t,const S& value,unsigned width){
    if(width==1)return value;Lines members(width,llvm_type(t)+" "+value);return "<"+join(members,", ")+">";
}
inline bool ir_reachable_division(const Kernel& k,size_t root){
    std::vector<size_t> todo{root};std::set<size_t> seen;
    while(!todo.empty()){auto id=todo.back();todo.pop_back();if(!seen.insert(id).second)continue;
        auto& n=k.nodes[id];if(n.op=="/")return true;for(auto a:n.args)todo.push_back(a);}
    return false;
}
inline bool ir_sparse_select(const Kernel& k,size_t id){
    const Node& n=k.nodes[id];
    if(n.op!="select"||n.ty!="u64")return false;
    auto zero=[&](size_t x){return k.nodes[x].op=="literal"&&k.nodes[x].value=="UINT64_C(0)";};
    if(!zero(n.args[1])&&!zero(n.args[2]))return false;
    size_t arm=zero(n.args[1])?n.args[2]:n.args[1];
    auto inputs=[&](size_t root){
        std::set<size_t> seen;std::set<S> arrays;std::vector<size_t> todo{root};
        while(!todo.empty()){
            size_t i=todo.back();todo.pop_back();if(!seen.insert(i).second)continue;
            const auto& x=k.nodes[i];if(x.op=="param"&&x.vec)arrays.insert(x.value);
            for(auto a:x.args)todo.push_back(a);
        }
        return arrays;
    };
    auto payload=inputs(arm);
    if(payload.size()>=3)return true;
#if defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
    // Equality-filtered two-input payloads may have a third, independent
    // selector column. Keep payload loads and full-width multiplication
    // conditional when the zero arm is the unmatched case.
    if(payload.size()<2||!zero(n.args[2])||k.nodes[n.args[0]].op!="==")return false;
    auto predicate=inputs(n.args[0]);
    for(const auto& array:predicate)if(!payload.count(array))return true;
#endif
    return false;
}
inline bool ir_vector_safe(const Kernel& k,const Subs& reds,bool relaxed){
    // Strict f64 reduction must keep left-to-right accumulation. Division can
    // be lazy behind select/and/or. Keep it scalar regardless of math mode.
    if(!relaxed)for(auto& [id,r]:reds)if(k.nodes[id].ty=="f64")return false;
    return !ir_reachable_division(k,k.root);
}
inline unsigned ir_width(const Kernel& k,const Subs& reds,bool relaxed,unsigned request){
    if(!ir_vector_safe(k,reds,relaxed))return 1;
    if(request)return request;
    // Scalar-form cached maps let the target pipeline select vector width,
    // interleave count and tail handling. Hard-coding four logical lanes on
    // ARM64 can prevent NEON's target-dependent unrolling/interleaving.
    if(mapresult(k))return 1;
    // Let LLVM choose target-width vectorization and independent accumulators
    // for relaxed floating-point reductions instead of forcing narrow lanes.
    if(relaxed)for(auto& [id,r]:reds)if(k.nodes[id].ty=="f64")return 1;
    // Keep costly full-width integer multiply workloads in scalar IR so LLVM
    // can choose architecture-specific scalar/unroll/vector lowering. This is
    // especially important for NEON, which has no native 64x64 vector multiply.
    for(const auto& n:k.nodes)if(n.op=="*"&&n.ty=="u64"){
        const auto& a=k.nodes[n.args[0]];const auto& b=k.nodes[n.args[1]];
        auto small=[](const Node& v){return v.op=="literal"&&(v.value=="UINT64_C(0)"||v.value=="UINT64_C(1)"||v.value=="UINT64_C(2)"||v.value=="UINT64_C(3)"||v.value=="UINT64_C(4)"||v.value=="UINT64_C(8)"||v.value=="UINT64_C(16)");};
        if(!small(a)&&!small(b))return 1;
    }
    return 2; // portable 128-bit lanes for the common 64-bit element types
}
// Strict reductions can calculate multiple independent products at once, but
// combine them one by one in the original order. Never reassociate additions.
inline bool ir_ordered_block(const Kernel& k,const Subs& reds,bool relaxed,unsigned request){
    return !request&&!relaxed&&!mapresult(k)&&!reds.empty()&&
        std::all_of(reds.begin(),reds.end(),[&](const auto& r){return k.nodes[r.first].ty=="f64";})&&
        !ir_reachable_division(k,k.root);
}
// Scalar independent accumulators hide multiply/accumulate dependencies on
// targets without a native full-width packed 64-bit multiply. Only modular
// integer reductions can be regrouped exactly. Explicit lane-width choices
// greater than one take precedence; conditional/dividing payloads are left alone.
inline unsigned ir_scalar_unroll(const Kernel& k,const Subs& reds,unsigned width,unsigned request){
    if(width>1||mapresult(k)||reds.empty()||ir_reachable_division(k,k.root))return 1;
    for(const auto& r:reds)if(k.nodes[r.first].ty!="u64")return 1;
    for(size_t i=0;i<k.nodes.size();++i)if(ir_sparse_select(k,i))return 1;
    if(request)return request;
#if defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
    // The automatic mode applies only to scalar-form integer multiplication
    // reductions. Simple packed add/count reductions retain their SIMD path.
    for(const auto& n:k.nodes)if(n.op=="*"&&n.ty=="u64")return 4;
#endif
    return 1;
}
inline bool ir_stream_map(const Kernel& k,unsigned request){
    // x86-64 guarantees SSE2; a cache-line aligned vector store can use
    // non-temporal instructions even for baseline portable objects. ARM64
    // retains ordinary LLVM vectorization until measured separately.
#if defined(__x86_64__) || defined(_M_X64)
    return !request&&mapresult(k)&&k.result!="bool"&&!ir_reachable_division(k,k.root);
#else
    (void)k;(void)request;return false;
#endif
}
struct IRFunction {
    const Kernel& k;const Subs reds;bool map,relaxed,ordered,stream_map,streaming=false;unsigned width,unroll,unroll_metadata;
    Lines code;size_t seq=0,labels=0;S block="entry",index;unsigned lanes=1;
    explicit IRFunction(const Kernel& kernel,bool fast,unsigned vector_width,unsigned scalar_unroll,unsigned metadata):k(kernel),reds(reductions(k)),map(mapresult(k)),relaxed(fast),ordered(ir_ordered_block(k,reds,fast,vector_width)),stream_map(ir_stream_map(k,vector_width)),width(ordered?
#if defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
        2
#else
        4
#endif
        :ir_width(k,reds,fast,vector_width)),unroll(ir_scalar_unroll(k,reds,(scalar_unroll>1&&!vector_width)?1:width,scalar_unroll?scalar_unroll:(vector_width?1u:0u))),unroll_metadata(metadata){if(unroll>1)width=1;}
    void line(const S& s){require(code.size()<MAX_TOKENS,"LLVM instruction limit exceeded");code.push_back("  "+s);}
    S let(const S& rhs){S v="%v"+num(++seq);line(v+" = "+rhs);return v;}
    S label(const S& name){return name+num(++labels);}
    void start(const S& b){code.push_back(b+":");block=b;}
    void jump(const S& b){line("br label %"+b);}
    void branch(const S& cond,const S& a,const S& b){line("br i1 "+cond+", label %"+a+", label %"+b);}
    S ty(const S& t)const{return ir_type(t,lanes);}
    S constant(const S& t,const S& x)const{return ir_splat_constant(t,x,lanes);}
    S fop(const S& op)const{return op+(relaxed?" fast ":" ");}
    S splat(const S& t,const S& value){
        if(lanes==1)return value;
        S ins=let("insertelement "+ty(t)+" poison, "+llvm_type(t)+" "+value+", i32 0");
        return let("shufflevector "+ty(t)+" "+ins+", "+ty(t)+" poison, <"+num(lanes)+" x i32> zeroinitializer");
    }
    // Memo tables are copied for lazy branches, so only dominating SSA values
    // are reused. Leaf expressions have no mutation or allocation.
    S expr(size_t id,Subs& memo,size_t depth=0){
        require(depth<512,"LLVM expression nesting exceeds limit");
        if(memo.count(id))return memo.at(id);
        const auto& n=k.nodes[id];S value;
        if(n.op=="literal")value=constant(n.ty,ir_literal(n));
        else if(n.op=="param"){
            S p="%p"+n.value;
            if(n.vec){
                S ptr=let(ir_gep+llvm_memtype(n.ty)+", ptr "+p+", i64 "+index);
                S mem=ir_mem_type(n.ty,lanes);unsigned alignment=n.ty=="bool"?1:8;
                value=let("load "+mem+", ptr "+ptr+", align "+num(alignment));
                if(n.ty=="bool")value=let("icmp ne "+mem+" "+value+", zeroinitializer");
            }else{
                if(n.ty=="bool")p=let("icmp ne i64 "+p+", 0");
                value=splat(n.ty,p);
            }
        }else if(is(n.op,{"select","&&","||"})&&lanes==1&&(ir_reachable_division(k,id)||ir_sparse_select(k,id))){
            S cond=expr(n.args[0],memo,depth+1);
            S yes=label("yes"),no=label("no"),done=label("merge");
            branch(cond,yes,no);
            start(yes);Subs a=memo;S x=n.op=="||"?"true":expr(n.args[1],a,depth+1);S xblock=block;jump(done);
            start(no);Subs b=memo;S y=n.op=="select"?expr(n.args[2],b,depth+1):n.op=="&&"?"false":expr(n.args[1],b,depth+1);S yblock=block;jump(done);
            start(done);value=let("phi "+ty(n.ty)+" [ "+x+", %"+xblock+" ], [ "+y+", %"+yblock+" ]");
        }else{
            Lines a;for(auto child:n.args)a.push_back(expr(child,memo,depth+1));
            if(n.op=="select")value=let("select "+ty("bool")+" "+a[0]+", "+ty(n.ty)+" "+a[1]+", "+ty(n.ty)+" "+a[2]);
            else if(n.op=="unary!")value=let("xor "+ty("bool")+" "+a[0]+", "+constant("bool","true"));
            else if(n.op=="unary~")value=let("xor "+ty("u64")+" "+a[0]+", "+constant("u64","-1"));
            else if(n.op=="unary-")value=n.ty=="f64"?let(fop("fneg")+ty(n.ty)+" "+a[0]):let("sub "+ty(n.ty)+" "+constant(n.ty,"0")+", "+a[0]);
            else if(is(n.op,{"==","!=","<","<=",">",">="})){
                S t=k.nodes[n.args[0]].ty;
                static const std::map<S,S> fp={{"==","oeq"},{"!=","une"},{"<","olt"},{"<=","ole"},{">","ogt"},{">=","oge"}};
                static const std::map<S,S> ip={{"==","eq"},{"!=","ne"},{"<","ult"},{"<=","ule"},{">","ugt"},{">=","uge"}};
                value=let((t=="f64"?"fcmp "+S(relaxed?"fast ":"")+fp.at(n.op):"icmp "+ip.at(n.op))+" "+ty(t)+" "+a[0]+", "+a[1]);
            }else{
                static const std::map<S,S> iops={{"+","add"},{"-","sub"},{"*","mul"},{"&","and"},{"|","or"},{"^","xor"},{"<<","shl"},{">>","lshr"},{"&&","and"},{"||","or"}};
                static const std::map<S,S> fops={{"+","fadd"},{"-","fsub"},{"*","fmul"},{"/","fdiv"}};
                S op=n.ty=="f64"?fop(fops.at(n.op)):iops.at(n.op)+" ";
                if(is(n.op,{"<<",">>"}))a[1]=let("and "+ty("u64")+" "+a[1]+", "+constant("u64","63"));
                value=let(op+ty(n.ty)+" "+a[0]+", "+a[1]);
            }
        }
        memo[id]=value;return value;
    }
    void body(bool vector,const S& acc_suffix="s"){
        Subs memo;
        if(map){
            S value=expr(k.root,memo);
            if(k.result=="bool")value=let("zext "+ty("bool")+" "+value+" to "+ir_mem_type("bool",lanes));
            S ptr=let(ir_gep+llvm_memtype(k.result)+", ptr %out, i64 "+index);
            line("store "+ir_mem_type(k.result,lanes)+" "+value+", ptr "+ptr+", align "+num(streaming?64:(k.result=="bool"?1:8))+(streaming?", !nontemporal !0":""));
        }else for(auto& [id,r]:reds){
            auto& red=k.nodes[id];S value=expr(red.args[0],memo);
            if(red.op=="count")value=let("zext "+ty("bool")+" "+value+" to "+ty("u64"));
            if(vector&&ordered){
                S addr="%"+r+"s",acc=let("load double, ptr "+addr);
                for(unsigned lane=0;lane<lanes;++lane){
                    S x=let("extractelement "+ty(red.ty)+" "+value+", i32 "+num(lane));
                    acc=let("fadd double "+acc+", "+x);
                }
                line("store double "+acc+", ptr "+addr);
                continue;
            }
            S addr="%"+r+(vector?"v":acc_suffix);S old=let("load "+ty(red.ty)+", ptr "+addr);
            S next=let((red.ty=="f64"?fop("fadd"):"add ")+ty(red.ty)+" "+old+", "+value);
            line("store "+ty(red.ty)+" "+next+", ptr "+addr);
        }
    }
    void loop(bool vector,const S& bound=""){
        lanes=vector?width:1;S head=label("loop"),work=label("work"),done=label("end");
        jump(head);start(head);index=let("load i64, ptr %index");
        S cond=let("icmp ult i64 "+index+", "+(bound.empty()?(vector?"%vectorlimit":"%len"):bound));
        branch(cond,work,done);start(work);body(vector);
        S next=let(ir_index_add+index+", "+num(lanes));line("store i64 "+next+", ptr %index");jump(head);start(done);
    }
    void scalar_unrolled(){
        lanes=1;
        S limit=let("and i64 %len, -"+num(unroll));
        S head=label("unroll"),work=label("work"),done=label("end");
        jump(head);start(head);S base=let("load i64, ptr %index");
        S cond=let("icmp ult i64 "+base+", "+limit);
        branch(cond,work,done);start(work);
        for(unsigned lane=0;lane<unroll;++lane){
            index=lane?let(ir_index_add+base+", "+num(lane)):base;
            body(false,lane?"u"+num(lane):"s");
        }
        S next=let(ir_index_add+base+", "+num(unroll));line("store i64 "+next+", ptr %index");
        line("br label %"+head+", !llvm.loop !"+num(unroll_metadata));start(done);
        for(const auto& [id,r]:reds){
            S sum=let("load i64, ptr %"+r+"s");
            for(unsigned lane=1;lane<unroll;++lane){
                S value=let("load i64, ptr %"+r+"u"+num(lane));
                sum=let("add i64 "+sum+", "+value);
            }
            line("store i64 "+sum+", ptr %"+r+"s");
        }
    }
    S generate(){
        if(!map&&reds.empty())return ""; // scalar expression stays checked C
        Lines args;for(size_t i=0;i<k.args.size();++i){
            auto& p=k.args[i];args.push_back((p.vec?ir_input_ptr:p.ty=="bool"?"i64":llvm_type(p.ty))+" %p"+num(i));
        }
        args.push_back("i64 %len");
        if(map)args.push_back(ir_output_ptr+" %out");
        else for(auto& [id,r]:reds)args.push_back(ir_output_ptr+" %out"+r);
        code.push_back("define hidden void @"+ir_symbol(k)+"("+join(args,", ")+") {");
        start("entry");line("%index = alloca i64, align 8");line("store i64 0, ptr %index");
        for(auto& [id,r]:reds){
            auto t=k.nodes[id].ty;S scalar=ir_type(t,1);
            line("%"+r+"s = alloca "+scalar+", align 8");line("store "+scalar+" "+(t=="f64"?"0.000000e+00":"0")+", ptr %"+r+"s");
            for(unsigned lane=1;lane<unroll;++lane){S acc="%"+r+"u"+num(lane);line(acc+" = alloca i64, align 8");line("store i64 0, ptr "+acc);}
            if(width>1&&!ordered){S v=ir_type(t,width);line("%"+r+"v = alloca "+v);line("store "+v+" zeroinitializer, ptr %"+r+"v");}
        }
        if(stream_map){
            // Large output streaming: peel to a whole cache-line boundary,
            // stream only whole lines, fence once, then write the short tail.
            // Smaller output and explicit lane choices use cached stores.
            S large=let("icmp uge i64 %len, 524288");
            S stream=label("stream"),cached=label("cached");
            branch(large,stream,cached);start(stream);
            S address=let("ptrtoint ptr %out to i64"),neg=let("sub i64 0, "+address);
            S bytes=let("and i64 "+neg+", 63"),prefix=let("lshr i64 "+bytes+", 3");
            loop(false,prefix);
            S remain=let("sub i64 %len, "+prefix),whole=let("and i64 "+remain+", -8"),limit=let("add i64 "+prefix+", "+whole);
            unsigned saved=width;width=8;streaming=true;loop(true,limit);streaming=false;width=saved;
            line("fence seq_cst");loop(false);line("ret void");
            start(cached);loop(false);line("ret void");code.push_back("}");return join(code,"\n")+"\n";
        }
        if(unroll>1)scalar_unrolled();
        if(width>1){
            line("%vectorlimit = and i64 %len, -"+num(width));loop(true);
            if(!ordered)for(auto& [id,r]:reds){
                S t=k.nodes[id].ty,v=ir_type(t,width),scalar=llvm_type(t);
                S a=let("load "+v+", ptr %"+r+"v"),sum=t=="f64"?"0.000000e+00":"0";
                for(unsigned i=0;i<width;++i){S elem=let("extractelement "+v+" "+a+", i32 "+num(i));sum=let((t=="f64"?fop("fadd"):"add ")+scalar+" "+sum+", "+elem);}
                line("store "+scalar+" "+sum+", ptr %"+r+"s");
            }
        }
        loop(false);
        for(auto& [id,r]:reds){S t=llvm_type(k.nodes[id].ty);S a=let("load "+t+", ptr %"+r+"s");line("store "+t+" "+a+", ptr %out"+r+", align 8");}
        line("ret void");code.push_back("}");return join(code,"\n")+"\n";
    }
};
inline S generate_llvm_ir(const std::vector<Kernel>& kernels,bool relaxed,unsigned width,unsigned scalar_unroll=0){
    S ir="; Aevrix typed LLVM kernel leaves. Public validation and scheduling are separate.\n";
    Lines metadata={"!0 = !{i32 1}","!1 = !{!\"llvm.loop.vectorize.enable\", i1 false}","!2 = !{!\"llvm.loop.unroll.disable\"}"};
    for(auto& k:kernels){
        unsigned md=unsigned(metadata.size());IRFunction f(k,relaxed,width,scalar_unroll,md);
        ir+=f.generate();require(ir.size()<=MAX_C,"generated LLVM IR exceeds 16 MiB");
        if(f.unroll>1)metadata.push_back("!"+num(md)+" = distinct !{!"+num(md)+", !1, !2}");
    }
    return ir+join(metadata,"\n")+"\n";
}
}
