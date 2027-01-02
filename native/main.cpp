#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "kernel.hpp"
#include "llvm_ir.hpp"
#include "llvm_native.hpp"
#include "embedded_runtime.hpp"
#include "ai.hpp"
#include "docs.hpp"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <random>
#include <thread>
#include <future>
#include <chrono>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#include <spawn.h>
extern char **environ;
#endif
namespace av {
constexpr const char* VERSION="1.0.0";
inline S platform(){
#if defined(_WIN32)
 return "windows";
#elif defined(__APPLE__)
 return "macos";
#elif defined(__FreeBSD__)
 return "freebsd";
#elif defined(__OpenBSD__)
 return "openbsd";
#elif defined(__NetBSD__)
 return "netbsd";
#elif defined(__DragonFly__)
 return "dragonfly";
#elif defined(__sun)
 return "illumos";
#elif defined(__ANDROID__)
 return "android";
#else
 return "linux";
#endif
}
inline S arch(){
#if defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
 return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
 return "x86_64";
#else
 return "unsupported";
#endif
}
inline S env(const char* key){const char* p=std::getenv(key);return p?p:"";}
inline Lines command_words(const S& s){
    Lines out;S v;char quote=0;bool active=false;
    for(size_t i=0;i<s.size();i++){char c=s[i];if(c=='"'||c=='\''){if(!quote){quote=c;active=true;}else if(quote==c)quote=0;else v+=c;}
       else if(c=='\\'&&quote!='\''&&i+1<s.size()&&(s[i+1]=='"'||s[i+1]=='\''||s[i+1]==' '||s[i+1]=='\\')){v+=s[++i];active=true;}
       else if(!quote&&(c==' '||c=='\t')){if(active){out.push_back(v);v.clear();active=false;}}
       else{v+=c;active=true;}}
    require(!quote,"unterminated compiler command quote");if(active)out.push_back(v);require(!out.empty()&&!out[0].empty(),"empty compiler command");return out;
}
inline int execute(const Lines& args){
#ifdef _WIN32
    // CreateProcess invokes the backend directly. Quote all arguments using CRT rules.
    auto quote=[](const S& s){S r="\"";size_t sl=0;for(char c:s){if(c=='\\'){sl++;continue;}if(c=='"'){r+=S(sl*2+1,'\\');r+='"';}else{r+=S(sl,'\\');r+=c;}sl=0;}r+=S(sl*2,'\\');r+='"';return r;};
    Lines q;for(auto& x:args)q.push_back(quote(x));S cmd=join(q," ");
    std::vector<char> command(cmd.begin(),cmd.end());command.push_back(0);
    STARTUPINFOA si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
    require(CreateProcessA(nullptr,command.data(),nullptr,nullptr,TRUE,0,nullptr,nullptr,&si,&pi)!=0,
            "cannot launch "+args[0]+" (Windows error "+std::to_string(GetLastError())+")");
    CloseHandle(pi.hThread);DWORD status=1;
    const bool ok=WaitForSingleObject(pi.hProcess,INFINITE)==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&status);
    CloseHandle(pi.hProcess);require(ok,"cannot get compiler process status");return status<=255?static_cast<int>(status):1;
#else
    // posix_spawnp avoids running non-async-signal-safe library code in a forked
    // child of the multithreaded compiler during parallel translation-unit builds.
    std::vector<char*> a;for(auto& x:args)a.push_back(const_cast<char*>(x.c_str()));a.push_back(nullptr);
    pid_t pid;const int error=posix_spawnp(&pid,a[0],nullptr,nullptr,a.data(),::environ);
    require(!error,"cannot launch "+args[0]+" (POSIX error "+std::to_string(error)+")");
    int status;pid_t rc;do{rc=waitpid(pid,&status,0);}while(rc<0&&errno==EINTR);require(rc==pid,"waitpid failed");return WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
#endif
}
struct Temp{
    fs::path path;
    explicit Temp(const fs::path& parent){
#ifdef _WIN32
        std::random_device r;for(int n=0;n<64;n++){auto p=parent/(".aevc-"+num(r())+"-"+num(r()));if(fs::create_directory(p)){path=p;break;}}require(!path.empty(),"cannot create private compiler directory");
#else
        auto s=(parent/".aevc-XXXXXX").string();std::vector<char> b(s.begin(),s.end());b.push_back(0);auto p=mkdtemp(b.data());require(p,"cannot create private compiler directory");path=p;
#endif
    }
    ~Temp(){std::error_code e;fs::remove_all(path,e);}
};
inline void replace_file(const fs::path& from,const fs::path& to){
#ifdef _WIN32
    require(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0,"cannot replace "+to.string());
#else
    fs::rename(from,to);
#endif
}
struct Config{
    S cmd,cc,target="host",backend="c",llvm_cc;Lines program_args;fs::path source,out;std::vector<fs::path> kernels;unsigned threads=0,llvm_width=0,llvm_unroll=0,opt_level=3,build_jobs=1;bool opt_explicit=false,profile_build=false,native=false,relaxed=false,release=false,lto=false,sanitize=false,ubsan=false;
};
inline void help(){std::cout<<"Aevrix native compiler "<<VERSION<<"\n"
    "Usage: aevc check SOURCE [--kernels FILE]\n"
    "       aevc emit SOURCE [-o FILE.c] [--threads N] [--kernels FILE]\n"
    "       aevc emit-ir KERNEL [-o FILE.ll] [--llvm-vector-width auto|1|2|4|8] [--llvm-unroll auto|1|2|4|8]\n"
    "       aevc build SOURCE [-o PROGRAM] [--release|--native] [--threads N]\n"
    "          [--cc COMMAND] [--target OS] [--kernels FILE] [--lto]\n"
    "          [--fast-math] [--sanitize|--ubsan] [--opt-level 0|1|2|3]\n"
    "          [--build-jobs N] [--profile-build]\n"
    "          [--backend c|llvm] [--llvm-cc COMMAND] [--llvm-vector-width auto|1|2|4|8] [--llvm-unroll auto|1|2|4|8]\n"
    "       aevc run SOURCE [--release] [-- PROGRAM_ARGS...]\n"
    "       aevc ai --help\n"
    "       aevc docs [--port N] [--root website]\n"
    "       aevc stdlib\n"
    "       aevc pkg --help\n"
    "       aevc cluster --help\n"
    "       aevc --host | --version | --llvm-info\n"
    "Native frontend: no Python required. Default C11 backend; optional direct LLVM compute kernels.\n";}
inline Config parse_args(int argc,char** argv){
    Config c;require(argc>=2,"missing command; use --help");c.cmd=argv[1];require(is(c.cmd,{"check","emit","emit-ir","build","run"}),"unknown command "+c.cmd);if(c.cmd=="emit-ir")c.backend="llvm";
    for(int i=2;i<argc;i++){S v=argv[i];auto value=[&](){require(i+1<argc,"missing value for "+v);return S(argv[++i]);};
        if(v=="--"){require(c.cmd=="run"&&!c.source.empty(),"-- program arguments require run and source");while(++i<argc)c.program_args.push_back(argv[i]);break;}
        if(is(v,{"-o","--out"})){require(is(c.cmd,{"build","emit","emit-ir"}),"output is only valid for build or emit");c.out=fs::u8path(value());}
        else if(v=="--backend"){require(is(c.cmd,{"build","run"}),"--backend requires build or run");c.backend=value();require(is(c.backend,{"c","llvm"}),"backend must be c or llvm");}
        else if(v=="--llvm-cc"){require(is(c.cmd,{"build","run"}),"--llvm-cc requires build or run");c.llvm_cc=value();}
        else if(v=="--llvm-vector-width"||v=="--llvm-unroll"){
            require(is(c.cmd,{"build","run","emit-ir"}),v+" requires build, run or emit-ir");
            S w=value();require(is(w,{"auto","1","2","4","8"}),v+" must be auto, 1, 2, 4 or 8");unsigned n=w=="auto"?0:unsigned(std::stoul(w));if(v=="--llvm-unroll")c.llvm_unroll=n;else c.llvm_width=n;
        }
        else if(v=="--kernels")c.kernels.push_back(fs::u8path(value()));
        else if(v=="--opt-level"||v=="--build-jobs"){
            require(is(c.cmd,{"build","run"}),v+" requires build or run");
            S arg=value();unsigned n=0;auto p=std::from_chars(arg.data(),arg.data()+arg.size(),n);
            require(p.ec==std::errc()&&p.ptr==arg.data()+arg.size(),"invalid "+v+" value");
            if(v=="--opt-level"){require(n<=3,"optimization level must be 0..3");c.opt_level=n;c.opt_explicit=true;}
            else{require(n>=1&&n<=16,"build jobs must be 1..16");c.build_jobs=n;}
        }
        else if(v=="--profile-build"){require(is(c.cmd,{"build","run"}),"--profile-build requires build or run");c.profile_build=true;}
        else if(v=="--threads"){S s=value();unsigned n=0;auto p=std::from_chars(s.data(),s.data()+s.size(),n);require(p.ec==std::errc()&&p.ptr==s.data()+s.size()&&n>=1&&n<=32,"threads must be 1..32");c.threads=n;}
        else if(v=="--fast-math"){require(c.cmd!="check","fast-math requires emit or build");c.relaxed=true;}
        else if(v=="--cc"||v=="--target"||v=="--release"||v=="--native"||v=="--lto"||v=="--sanitize"||v=="--ubsan"){
            require(is(c.cmd,{"build","run"}),v+" requires build or run");if(v=="--cc")c.cc=value();else if(v=="--target")c.target=value();else if(v=="--release")c.release=true;else if(v=="--native")c.native=true;else if(v=="--lto")c.lto=true;else if(v=="--sanitize")c.sanitize=true;else c.ubsan=true;
        }else if(v=="--help"||v=="-h"){help();std::exit(0);}else{require(!v.empty()&&v[0]!='-'&&c.source.empty(),"unexpected argument "+v);c.source=fs::u8path(v);}
    }
    require(!c.source.empty(),"missing source");require(is(c.target,{"host","linux","windows","macos","freebsd","openbsd","netbsd","dragonfly","illumos","android"}),"unsupported target");if(c.target=="host")c.target=platform();require(c.cmd!="run"||c.target==platform(),"run requires the host target");
    if(c.cc.empty())c.cc=env("CC");if(c.target!=platform()){require(!c.cc.empty(),"cross compilation requires explicit --cc or CC");require(!c.native&&!c.release,"host CPU tuning cannot target a different OS");}
    if(c.cc.empty()) {
#ifdef _WIN32
#ifdef __clang__
        c.cc="clang";
#else
        c.cc="gcc";
#endif
#else
        c.cc="cc";
#endif
    }
    require(c.backend=="llvm"||(!c.llvm_width&&!c.llvm_unroll&&c.llvm_cc.empty()),"LLVM options require --backend llvm");
    if(c.backend=="llvm"){
        require(!(c.llvm_unroll>1&&c.llvm_width>1),"scalar unroll and explicit packed vector width are mutually exclusive");
        require(c.target==platform(),"LLVM backend currently requires the host target");
        require(!c.sanitize&&!c.ubsan&&!c.lto,"LLVM backend does not support sanitizer or LTO flags; use --backend c for those checks");
    }
    require(!(c.opt_explicit&&(c.sanitize||c.ubsan)),"sanitizer builds use optimization level 1");
    if(c.release){require(!c.sanitize&&!c.ubsan,"--release and sanitizers are mutually exclusive");c.native=true;if(!c.threads)c.threads=std::min(4u,std::max(1u,std::thread::hardware_concurrency()));}
    if(!c.threads)c.threads=1;return c;
}
inline Lines flags(const Config& c){Lines a=command_words(c.cc);append(a,{"-std=c11","-O"+num(c.opt_level),"-ffp-contract=off"});if(c.target!="windows")a.push_back("-fPIC");else a.push_back("-D_WIN32_WINNT=0x0602");
    if(c.native){
#if defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
        // ARM64 native tuning support differs by toolchain; the conservative
        // release default keeps the architecture baseline on ARM64.
        // Explicit --native requests CPU tuning; --release still enables workers.
        if(!c.release)a.push_back("-mcpu=native");
#else
        a.push_back("-march=native");
#endif
    }if(c.relaxed){
        // Relax arithmetic ordering, not finite-value assumptions: standard-library
        // checks (sort, parsing, formatting, conversion, JSON) must remain effective
        // even on Clang, which can otherwise fold integer exponent-bit checks.
        append(a,{"-ffast-math","-fno-finite-math-only"});
    }if(c.threads>1&&c.target!="windows")a.push_back("-pthread");if(c.lto)a.push_back("-flto");
    if(c.sanitize||c.ubsan)append(a,{"-O1","-g","-fno-omit-frame-pointer",c.sanitize?"-fsanitize=address,undefined":"-fsanitize=undefined"});return a;
}
inline void compile_ir(const Config& c,const S& ir,const fs::path& path,const fs::path& obj){
    write(path,ir);
    bool tune=c.native&&!(c.release&&arch()=="arm64");
#if defined(__linux__)
    if(c.llvm_cc.empty()){LLVMNative llvm;if(llvm.lib){llvm.emit(ir,obj,tune,arch(),c.opt_level);return;}}
#endif
    S driver=c.llvm_cc.empty()?"clang":c.llvm_cc;
    Lines args=command_words(driver);append(args,{"-O"+num(c.opt_level),"-Wno-override-module","-x","ir","-c",path.string(),"-o",obj.string()});
    if(c.target!="windows")args.push_back("-fPIC");
    if(tune)args.push_back(arch()=="arm64"?"-mcpu=native":"-march=native");
    int rc=execute(args);require(rc==0,"LLVM IR compilation failed; install Clang or specify --llvm-cc COMMAND");
}
}
#include "package.hpp"
#include "cluster.hpp"
namespace av {
inline int main_impl(int argc,char** argv){
    if(argc==2&&S(argv[1])=="--llvm-info"){
#if defined(__linux__)
        LLVMNative llvm;if(llvm.lib){std::cout<<llvm.name<<" (native LLVM C API)\n";return 0;}
#endif
        std::cout<<"clang IR driver (install Clang 17+ or specify --llvm-cc)\n";return 0;
    }

    if(argc==2&&S(argv[1])=="--host"){std::cout<<platform()<<"-"<<arch()<<"\n";return 0;}
    if(argc==2&&S(argv[1])=="--version"){std::cout<<VERSION<<" (native C++ frontend)\n";return 0;}if(argc==1||(argc==2&&is(S(argv[1]),{"--help","-h"}))){help();return argc==1?1:0;}
    if(S(argv[1])=="cluster")return cluster_main(argc,argv);
    if(S(argv[1])=="pkg")return package_main(argc,argv);
    if(S(argv[1])=="ai")return ai_main(argc,argv);
    if(S(argv[1])=="docs")return docs_main(argc,argv);
    if(S(argv[1])=="stdlib"){for(auto& [n,s]:builtins)std::cout<<n<<"("<<join(s.args,", ")<<") -> "<<s.result<<"\n";for(auto& sig:convenience_signatures())std::cout<<sig<<"\n";return 0;}
    auto build_started=std::chrono::steady_clock::now();
    Config c=parse_args(argc,argv);auto project=load_project(c.source);bool kernel=project.kind=="kernel";require(c.cmd!="run"||!kernel,"run requires a standalone general program, not a kernel library");std::set<fs::path> protect=project.files;std::vector<Kernel> kernels;std::set<S> names;
    if(kernel){require(c.kernels.empty(),"--kernels is only valid for fn programs");kernels=KernelParser(project.tokens).parse();}
    else for(auto& path:c.kernels){auto p=load_project(path);require(p.kind=="kernel","--kernels requires kernel declarations");protect.insert(p.files.begin(),p.files.end());for(auto& k:KernelParser(p.tokens).parse()){require(names.insert(k.name).second,"duplicate kernel "+k.name);kernels.push_back(std::move(k));}}
    for(auto& k:kernels)optimize_additive_reductions(k);
    bool direct=c.backend=="llvm";S ir;
    if(direct){
        require(!kernels.empty(),"LLVM backend currently supports compute kernels; attach them with --kernels, or use --backend c");
        ir=generate_llvm_ir(kernels,c.relaxed,c.llvm_width,c.llvm_unroll);
        require(ir.find("define hidden void")!=S::npos,"LLVM backend requires at least one array map or reduction");
    }
    if(c.cmd=="emit-ir"){
        require(kernel,"emit-ir requires a kernel source file");
        if(c.out.empty())c.out=c.source.stem().string()+".ll";
        c.out=fs::weakly_canonical(fs::absolute(c.out));require(!protect.count(c.out),"output would overwrite source");
        fs::create_directories(c.out.parent_path());Temp tmp(c.out.parent_path());auto f=tmp.path/"kernel.ll";write(f,ir);replace_file(f,c.out);
        std::cout<<c.out.string()<<"\n";return 0;
    }
    S code,header;std::set<S> runtime_units;if(kernel){auto pair=generate_kernels(kernels,c.threads,c.relaxed,direct);code=std::move(pair.first);header=std::move(pair.second);}
    else{auto expanded=specialize_generics(project.tokens);General g(expanded);S wrapper=attach(g,kernels);if(!kernels.empty())code=generate_kernels(kernels,c.threads,c.relaxed,direct).first;code+=g.generate(wrapper);runtime_units=std::move(g.runtime_units);}
    require(code.size()<=MAX_C,"generated C exceeds 16 MiB");if(c.cmd=="check"){std::cout<<"OK\n";return 0;}
    auto frontend_done=std::chrono::steady_clock::now();
    fs::path h,parent;
    if(c.cmd=="run")parent=fs::temp_directory_path();
    else{
    if(c.out.empty()){c.out=c.source.stem();if(c.cmd=="emit")c.out+=".c";else if(kernel)c.out+=c.target=="windows"?".dll":c.target=="macos"?".dylib":".so";else if(c.target=="windows")c.out+=".exe";}
    c.out=fs::weakly_canonical(fs::absolute(c.out));require(!protect.count(c.out),"output would overwrite source");h=c.out;h.replace_extension(".h");h=fs::weakly_canonical(h);if(kernel)require(h!=c.out&&!protect.count(h),"header would overwrite source or output");
    parent=c.out.parent_path();fs::create_directories(parent);
    }
    Temp tmp(parent);auto src=tmp.path/"program.c",bin=tmp.path/(c.target=="windows"?"program.exe":"program.bin");write(src,code);
    if(c.cmd=="emit")replace_file(src,c.out);
    else{
        Lines args=flags(c);
        if(kernel){args.push_back(c.target=="macos"?"-dynamiclib":"-shared");if(c.target=="windows"&&!direct)args.push_back("-Wl,--export-all-symbols");append(args,{src.string(),"-o",bin.string()});}
        else{
            if(runtime_units.count("av_task")){args.push_back("-DAV_ENABLE_TASKS");if(c.target!="windows")args.push_back("-pthread");}
            write(tmp.path/"av_runtime.h",av_runtime_h);
            append(args,{"-I",tmp.path.string()});
            std::vector<fs::path> sources{src};
            const std::pair<const char*,const char*> units[]={{"av_runtime",av_runtime_c},{"av_db",av_db_c},{"av_std",av_std_c},{"av_json",av_json_c},{"av_http",av_http_c},{"av_dict",av_dict_c},{"av_task",av_task_c}};
            for(auto& unit:units)if(runtime_units.count(unit.first)){
                auto path=tmp.path/(S(unit.first)+".c");write(path,unit.second);sources.push_back(path);
            }
            // Independent translation units can compile concurrently. Each
            // invocation has private temporaries; link only after every job
            // succeeds, preserving optimization, target and sanitizer flags.
            if(c.build_jobs>1&&sources.size()>1){
                const Lines compile_flags=args;
                for(size_t begin=0;begin<sources.size();begin+=c.build_jobs){
                    std::vector<std::future<int>> jobs;
                    size_t end=std::min(sources.size(),begin+c.build_jobs);
                    for(size_t i=begin;i<end;++i){
                        auto obj=sources[i];obj.replace_extension(".o");
                        Lines cmd=compile_flags;append(cmd,{"-c",sources[i].string(),"-o",obj.string()});
                        args.push_back(obj.string());
                        jobs.push_back(std::async(std::launch::async,[cmd=std::move(cmd)]{return execute(cmd);}));
                    }
                    int failed=0;for(auto& job:jobs){int rc=job.get();if(rc&&!failed)failed=rc;}
                    require(!failed,"native object compilation failed (exit "+std::to_string(failed)+")");
                }
            }else for(auto& source:sources)args.push_back(source.string());
            append(args,{"-lm","-o",bin.string()});
            if(is(c.target,{"linux","android","illumos"}))args.push_back("-ldl");
        }
        if(direct){auto object=tmp.path/"kernels.o";compile_ir(c,ir,tmp.path/"kernels.ll",object);args.push_back(object.string());}
        int rc=execute(args);require(rc==0,"native backend failed (exit "+std::to_string(rc)+")");
        if(c.profile_build){
            auto done=std::chrono::steady_clock::now();
            auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
            std::cerr<<"aevc build profile: frontend_ms="<<ms(build_started,frontend_done)
                     <<" backend_ms="<<ms(frontend_done,done)<<" total_ms="<<ms(build_started,done)
                     <<" opt_level="<<(c.sanitize||c.ubsan?1:c.opt_level)<<" build_jobs="<<c.build_jobs<<"\n";
        }
        if(c.cmd=="run"){Lines run{bin.string()};append(run,c.program_args);return execute(run);}
        replace_file(bin,c.out);
    }
    if(kernel){auto t=tmp.path/"kernel.h";write(t,header);replace_file(t,h);std::cout<<h.string()<<"\n";}std::cout<<c.out.string()<<"\n";return 0;
}
}
int main(int argc,char** argv){try{return av::main_impl(argc,argv);}catch(const std::exception& e){std::cerr<<"aevc: error: "<<e.what()<<"\n";return 1;}}
