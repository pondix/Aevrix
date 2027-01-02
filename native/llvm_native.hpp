#pragma once
// Optional native LLVM object emission via the installed libLLVM C API.
// The regular compiler never requires or loads LLVM. On other platforms use
// clang's IR driver instead; see --llvm-cc. Restrict this loader to Linux.
#if defined(__linux__)
#include <dlfcn.h>
namespace av {
struct LLVMNative {
    using Ref=void*;
    void* lib=nullptr;S name;
    explicit LLVMNative(){
        for(auto name:{"libLLVM-21.so","libLLVM-20.so","libLLVM-19.so","libLLVM-18.so","libLLVM-17.so","libLLVM.so"})if((lib=dlopen(name,RTLD_NOW|RTLD_LOCAL))){this->name=name;break;}
    }
    ~LLVMNative(){if(lib)dlclose(lib);}
    LLVMNative(const LLVMNative&)=delete;LLVMNative& operator=(const LLVMNative&)=delete;
    template<class F> F get(const char* name){auto p=dlsym(lib,name);require(p,S("installed LLVM library is missing ")+name);return reinterpret_cast<F>(p);}
    void emit(const S& ir,const fs::path& output,bool native,const S& architecture,unsigned opt_level){
        auto context_create=get<Ref(*)()>("LLVMContextCreate");
        auto context_dispose=get<void(*)(Ref)>("LLVMContextDispose");
        auto memory=get<Ref(*)(const char*,size_t,const char*)>("LLVMCreateMemoryBufferWithMemoryRangeCopy");
        auto parse=get<int(*)(Ref,Ref,Ref*,char**)>("LLVMParseIRInContext");
        auto mod_dispose=get<void(*)(Ref)>("LLVMDisposeModule");
        auto msg_dispose=get<void(*)(char*)>("LLVMDisposeMessage");
        auto verify=get<int(*)(Ref,int,char**)>("LLVMVerifyModule");
        auto triple=get<char*(*)()>("LLVMGetDefaultTargetTriple");
        auto cpu=get<char*(*)()>("LLVMGetHostCPUName");
        auto features=get<char*(*)()>("LLVMGetHostCPUFeatures");
        auto find_target=get<int(*)(const char*,Ref*,char**)>("LLVMGetTargetFromTriple");
        auto machine_create=get<Ref(*)(Ref,const char*,const char*,const char*,int,int,int)>("LLVMCreateTargetMachine");
        auto machine_dispose=get<void(*)(Ref)>("LLVMDisposeTargetMachine");
        auto set_target=get<void(*)(Ref,const char*)>("LLVMSetTarget");
        auto data_create=get<Ref(*)(Ref)>("LLVMCreateTargetDataLayout");
        auto data_dispose=get<void(*)(Ref)>("LLVMDisposeTargetData");
        auto data_string=get<char*(*)(Ref)>("LLVMCopyStringRepOfTargetData");
        auto set_layout=get<void(*)(Ref,const char*)>("LLVMSetDataLayout");
        auto pass_create=get<Ref(*)()>("LLVMCreatePassBuilderOptions");
        auto pass_dispose=get<void(*)(Ref)>("LLVMDisposePassBuilderOptions");
        auto run_passes=get<Ref(*)(Ref,const char*,Ref,Ref)>("LLVMRunPasses");
        auto error_message=get<char*(*)(Ref)>("LLVMGetErrorMessage");
        auto error_dispose=get<void(*)(char*)>("LLVMDisposeErrorMessage");
        auto emit_file=get<int(*)(Ref,Ref,char*,int,char**)>("LLVMTargetMachineEmitToFile");
        S family=architecture=="arm64"?"AArch64":"X86";
        for(auto suffix:{"TargetInfo","Target","TargetMC","AsmPrinter"})get<void(*)()>(("LLVMInitialize"+family+suffix).c_str())();
        struct Lease{Ref p;void(*drop)(Ref);~Lease(){if(p)drop(p);}};
        struct Message{char* p;void(*drop)(char*);~Message(){if(p)drop(p);} S str()const{return p?p:"";}};
        Message t{triple(),msg_dispose},c{native?cpu():nullptr,msg_dispose},f{native?features():nullptr,msg_dispose};
        require(t.p,"LLVM returned no host triple");
        auto checked=[&](int rc,char* error,const S& prefix){Message m{error,msg_dispose};require(rc==0,prefix+m.str());};
        Ref target=nullptr;char* error=nullptr;int rc=find_target(t.p,&target,&error);checked(rc,error,"LLVM target: ");
        Lease tm{machine_create(target,t.p,c.p?c.p:"generic",f.p?f.p:"",int(opt_level),2,0),machine_dispose}; // requested optimization, PIC, default code model
        require(tm.p,"LLVM could not create target machine");
        Lease ctx{context_create(),context_dispose};require(ctx.p,"LLVM context allocation failed");
        Ref module=nullptr;error=nullptr;
        rc=parse(ctx.p,memory(ir.data(),ir.size(),"aevrix.ll"),&module,&error); // parser consumes the buffer
        Lease mod{module,mod_dispose};checked(rc,error,"LLVM IR parse: ");require(module,"LLVM returned no module");
        set_target(module,t.p);Lease layout{data_create(tm.p),data_dispose};require(layout.p,"LLVM target layout unavailable");
        Message layout_text{data_string(layout.p),msg_dispose};set_layout(module,layout_text.p);
        error=nullptr;rc=verify(module,2,&error);checked(rc,error,"LLVM IR verify: ");
        Lease options{pass_create(),pass_dispose};require(options.p,"LLVM pass options allocation failed");
        S pipeline="default<O"+num(opt_level)+">";
        if(auto e=run_passes(module,pipeline.c_str(),tm.p,options.p)){Message m{error_message(e),error_dispose};throw Error("LLVM optimization: "+m.str());}
        error=nullptr;rc=verify(module,2,&error);checked(rc,error,"LLVM optimized IR verify: ");
        S name=output.string();error=nullptr;rc=emit_file(tm.p,module,name.data(),1,&error);checked(rc,error,"LLVM object emission: ");
    }
};
}
#endif
