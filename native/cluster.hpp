#pragma once
// Native distributed u64 kernel execution, over stdio on local processes or
// authenticated OpenSSH sessions. Workers are precompiled, not remote code hosts.
#include <future>
#include <chrono>
#include <array>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#else
#include <fcntl.h>
#include <signal.h>
#endif
namespace av {
constexpr uint64_t CLUSTER_MAGIC=0x31564f5258495641ULL; // AVIXROV1 protocol tag
constexpr uint64_t CLUSTER_MAX_WORDS=16ULL*1024*1024;
inline uint64_t cluster_number(const S& s){uint64_t n=0;auto p=std::from_chars(s.data(),s.data()+s.size(),n);require(p.ec==std::errc()&&p.ptr==s.data()+s.size(),"expected unsigned integer: "+s);return n;}
inline void cluster_put(std::ostream& out,uint64_t v){char b[8];for(unsigned i=0;i<8;i++)b[i]=char(v>>(8*i));out.write(b,8);require(bool(out),"cluster write failed");}
inline uint64_t cluster_get(std::istream& in){unsigned char b[8];in.read(reinterpret_cast<char*>(b),8);require(bool(in),"truncated cluster response");uint64_t v=0;for(unsigned i=0;i<8;i++)v|=uint64_t(b[i])<<(8*i);return v;}
inline Kernel cluster_kernel(const fs::path& path,const S& name){
    auto p=load_project(path);require(p.kind=="kernel","cluster requires a kernel source module");
    for(auto& k:KernelParser(p.tokens).parse())if(k.name==name){
        require(k.result=="u64","distributed results must be u64 or u64[]");
        require(mapresult(k)||is(k.nodes[k.root].op,{"sum","count"}),"distributed scalar result must be a single sum(...) or count(...)");
        require(k.args.size()<=16&&std::all_of(k.args.begin(),k.args.end(),[](auto& a){return a.ty=="u64";}),"distributed kernel requires at most 16 u64 or u64[] parameters");
        require(std::any_of(k.args.begin(),k.args.end(),[](auto& a){return a.vec;}),"distributed kernel requires an array");
        require(std::none_of(k.nodes.begin(),k.nodes.end(),[](auto& n){return n.ty=="f64";}),"distributed kernels currently require integer/bool expressions");
        return k;
    }throw Error("kernel not found: "+name);
}
inline uint64_t cluster_signature(const Kernel& k){
    uint64_t h=14695981039346656037ULL;auto add=[&](const S& s){for(unsigned char c:s){h^=c;h*=1099511628211ULL;}h^=0xff;h*=1099511628211ULL;};
    add("Aevrix cluster v1");add(k.name);add(k.result);add(num(k.root));
    for(auto& a:k.args){add(a.ty);add(num(a.vec));}
    for(auto& n:k.nodes){add(n.op);add(n.ty);add(n.value);add(num(n.vec));add(num(n.red));for(auto a:n.args)add(num(a));add(";");}return h;
}
inline S cluster_worker_c(const Kernel& k,unsigned threads,bool direct){
    S c=generate_kernels({k},threads,false,direct).first;
    c+=R"AV(
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
static int cw_read(uint64_t *v){unsigned char b[8];if(fread(b,1,8,stdin)!=8)return 0;*v=0;for(unsigned i=0;i<8;i++)*v|=(uint64_t)b[i]<<(8*i);return 1;}
static int cw_write(uint64_t v){unsigned char b[8];for(unsigned i=0;i<8;i++)b[i]=(unsigned char)(v>>(8*i));return fwrite(b,1,8,stdout)==8;}
int main(void){
#ifdef _WIN32
    if(_setmode(_fileno(stdin),_O_BINARY)<0||_setmode(_fileno(stdout),_O_BINARY)<0)return 1;
#endif
    uint64_t magic,signature,n,job;
    if(!cw_read(&magic)||!cw_read(&signature)||!cw_read(&n)||!cw_read(&job))return 2;
)AV";
    size_t arrays=0;for(auto& a:k.args)arrays+=a.vec;
    c+="    if(magic!=UINT64_C("+num(CLUSTER_MAGIC)+")||signature!=UINT64_C("+num(cluster_signature(k))+")||n>UINT64_C("+num(CLUSTER_MAX_WORDS/(arrays+(mapresult(k)?1:0)))+"))return 3;\n";
    Lines call,cleanup;for(size_t i=0;i<k.args.size();++i){
        S p="arg"+num(i);
        if(k.args[i].vec){c+="    uint64_t *"+p+"=malloc((size_t)(n?n:1)*sizeof(uint64_t)); if(!"+p+")return 4;\n    for(size_t i=0;i<(size_t)n;i++)if(!cw_read(&"+p+"[i]))return 2;\n";append(call,{p,"(size_t)n"});cleanup.push_back("free("+p+");");}
        else{c+="    uint64_t "+p+"; if(!cw_read(&"+p+"))return 2;\n";call.push_back(p);}
    }
    c+="    if(fgetc(stdin)!=EOF||ferror(stdin))return 2;\n";
    if(mapresult(k)){c+="    uint64_t *out=malloc((size_t)(n?n:1)*sizeof(uint64_t));if(!out)return 4;\n";append(call,{"out","(size_t)n"});cleanup.push_back("free(out);");}
    else{c+="    uint64_t out=0;\n";call.push_back("&out");}
    c+="    if(av_"+k.name+"("+join(call,",")+")!=0)return 5;\n";
    c+="    if(!cw_write(magic)||!cw_write(signature)||!cw_write(job)||!cw_write("+S(mapresult(k)?"n":"1")+"))return 6;\n";
    c+=mapresult(k)?"    for(size_t i=0;i<(size_t)n;i++)if(!cw_write(out[i]))return 6;\n":"    if(!cw_write(out))return 6;\n";
    c+="    "+join(cleanup," ")+"\n    return fflush(stdout)==0?0:6;\n}\n";return c;
}
inline void cluster_process(const Lines& args,const fs::path& in,const fs::path& out,unsigned timeout){
#ifdef _WIN32
    // Explicit handle allowlist: concurrent workers cannot inherit each other's descriptors.
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    HANDLE fi=CreateFileW(in.c_str(),GENERIC_READ,FILE_SHARE_READ,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    HANDLE fo=CreateFileW(out.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    HANDLE er=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    struct Handles{HANDLE a,b,c;~Handles(){for(auto h:{a,b,c})if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}} handles{fi,fo,er};
    require(fi!=INVALID_HANDLE_VALUE&&fo!=INVALID_HANDLE_VALUE&&er!=INVALID_HANDLE_VALUE,"cannot open cluster worker pipes");
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
    std::vector<unsigned char> buffer(size);auto attrs=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
    require(InitializeProcThreadAttributeList(attrs,1,0,&size),"cannot initialize worker attribute list");
    struct Attr{LPPROC_THREAD_ATTRIBUTE_LIST p;~Attr(){DeleteProcThreadAttributeList(p);}} attr{attrs};
    HANDLE allowed[]{fi,fo,er};require(UpdateProcThreadAttribute(attrs,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,allowed,sizeof allowed,nullptr,nullptr),"cannot set worker handle list");
    auto quote=[](const S& s){S r="\"";size_t sl=0;for(char c:s){if(c=='\\'){sl++;continue;}if(c=='"'){r+=S(sl*2+1,'\\');r+='"';}else{r+=S(sl,'\\');r+=c;}sl=0;}r+=S(sl*2,'\\');return r+"\"";};
    Lines q;for(auto& a:args)q.push_back(quote(a));S cmd=join(q," ");std::vector<char> command(cmd.begin(),cmd.end());command.push_back(0);
    STARTUPINFOEXA si{};si.StartupInfo.cb=sizeof si;si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;si.StartupInfo.hStdInput=fi;si.StartupInfo.hStdOutput=fo;si.StartupInfo.hStdError=er;si.lpAttributeList=attrs;
    PROCESS_INFORMATION pi{};
    require(CreateProcessA(nullptr,command.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,nullptr,&si.StartupInfo,&pi),"cannot launch cluster worker "+args[0]);
    CloseHandle(pi.hThread);DWORD rc=WaitForSingleObject(pi.hProcess,timeout*1000),status=1;if(rc!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,INFINITE);}else GetExitCodeProcess(pi.hProcess,&status);CloseHandle(pi.hProcess);
    require(rc==WAIT_OBJECT_0&&status==0,"cluster worker failed or timed out ("+num(status)+")");
#else
    int fi=open(in.c_str(),O_RDONLY|O_CLOEXEC),fo=open(out.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(fi<0||fo<0){if(fi>=0)close(fi);if(fo>=0)close(fo);throw Error("cannot open cluster worker files");}
    std::vector<char*> a;for(auto& x:args)a.push_back(const_cast<char*>(x.c_str()));a.push_back(nullptr);
    pid_t pid=fork();if(pid==0){if(dup2(fi,STDIN_FILENO)<0||dup2(fo,STDOUT_FILENO)<0)_exit(126);close(fi);close(fo);execvp(a[0],a.data());_exit(127);}
    close(fi);close(fo);require(pid>0,"cannot launch cluster worker");
    auto end=std::chrono::steady_clock::now()+std::chrono::seconds(timeout);int status=0;
    for(;;){auto result=waitpid(pid,&status,WNOHANG);if(result==pid)break;if(result<0&&errno!=EINTR)throw Error("cluster worker wait failed");
        if(std::chrono::steady_clock::now()>=end){kill(pid,SIGKILL);while(waitpid(pid,&status,0)<0&&errno==EINTR){}throw Error("cluster worker timed out");}std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    require(WIFEXITED(status)&&WEXITSTATUS(status)==0,"cluster worker failed (exit "+num(WIFEXITED(status)?WEXITSTATUS(status):128)+")");
#endif
}
inline bool cluster_safe_remote(const S& s,bool path){
    if(s.empty()||s.front()=='-'||(path&&s.front()!='/'))return false;
    return std::all_of(s.begin(),s.end(),[&](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'||(path?c=='/':c=='@');});
}
inline int cluster_main(int argc,char** argv){
    if(argc<=2||is(S(argv[2]),{"--help","-h"})){std::cout<<"aevc cluster build SOURCE --kernel NAME -o WORKER [--backend c|llvm] [--threads N]\n"
        "aevc cluster run SOURCE --kernel NAME --worker PATH --node local|SSH_ALIAS [--node ...] --input LE64_FILE [--input ...] [--scalar UINT] [--output MAP_FILE] [--chunk-rows N] [--timeout SECONDS] [--ssh-config FILE]\n"
        "aevc cluster pack TEXT -o LE64_FILE | aevc cluster unpack LE64_FILE\n";return 0;}
    S command=argv[2];require(is(command,{"build","run","pack","unpack"})&&argc>=4,"invalid cluster command");
    fs::path source=fs::u8path(argv[3]),out,worker,sshconfig;S name,backend="c",llvmcc;Lines nodes;std::vector<fs::path> inputs;std::vector<uint64_t> scalars;uint64_t chunk=1048576,timeout=120,threads=1;
    for(int i=4;i<argc;i++){S flag=argv[i];auto val=[&](){require(i+1<argc,"missing "+flag);return S(argv[++i]);};if(flag=="--kernel")name=val();else if(flag=="-o"||flag=="--output")out=fs::u8path(val());else if(flag=="--worker")worker=fs::u8path(val());else if(flag=="--node")nodes.push_back(val());else if(flag=="--ssh-config")sshconfig=fs::absolute(fs::u8path(val()));else if(flag=="--input")inputs.push_back(fs::u8path(val()));else if(flag=="--scalar")scalars.push_back(cluster_number(val()));else if(flag=="--chunk-rows")chunk=cluster_number(val());else if(flag=="--timeout")timeout=cluster_number(val());else if(flag=="--threads")threads=cluster_number(val());else if(flag=="--backend")backend=val();else if(flag=="--llvm-cc")llvmcc=val();else throw Error("unknown cluster option "+flag);}
    auto output=[&](){require(!out.empty(),"output path required");out=fs::weakly_canonical(fs::absolute(out));require(out!=fs::weakly_canonical(fs::absolute(source)),"output would overwrite source");fs::create_directories(out.parent_path());};
    if(command=="pack"){
        output();std::ifstream in(source);require(bool(in),"cannot open text input");Temp tmp(out.parent_path());auto f=tmp.path/"data";std::ofstream o(f,std::ios::binary);S s;while(in>>s)cluster_put(o,cluster_number(s));require(in.eof()&&!in.bad(),"invalid text input");o.close();require(bool(o),"cannot finish data");replace_file(f,out);return 0;}
    if(command=="unpack"){std::ifstream in(source,std::ios::binary);require(bool(in)&&fs::file_size(source)%8==0,"invalid LE64 file");for(uint64_t i=0,n=fs::file_size(source)/8;i<n;i++)std::cout<<cluster_get(in)<<"\n";return 0;}
    require(!name.empty(),"--kernel NAME required");Kernel k=cluster_kernel(source,name);
    if(command=="build"){
        output();require(!load_project(source).files.count(out),"output would overwrite imported source");require(threads>=1&&threads<=32&&is(backend,{"c","llvm"})&&(backend=="llvm"||llvmcc.empty()),"invalid worker build settings");
        Config cfg;cfg.target=platform();cfg.threads=unsigned(threads);cfg.backend=backend;cfg.llvm_cc=llvmcc;cfg.cc=env("CC");if(cfg.cc.empty())cfg.cc=platform()=="windows"?(arch()=="arm64"?"clang":"gcc"):"cc";
        Temp tmp(out.parent_path());auto c=tmp.path/"worker.c",bin=tmp.path/(platform()=="windows"?"worker.exe":"worker");write(c,cluster_worker_c(k,cfg.threads,backend=="llvm"));
        Lines args=flags(cfg);append(args,{c.string(),"-o",bin.string()});if(backend=="llvm"){auto obj=tmp.path/"worker.o";compile_ir(cfg,generate_llvm_ir({k},false,0),tmp.path/"worker.ll",obj);args.push_back(obj.string());}
        require(execute(args)==0,"worker compilation failed");replace_file(bin,out);std::cout<<out.string()<<"\n";return 0;
    }
    size_t arrays=0;for(auto& a:k.args)arrays+=a.vec;
    require(inputs.size()==arrays&&scalars.size()==k.args.size()-arrays,"provide one --input per array and --scalar per scalar, in declaration order");
    require(!nodes.empty()&&nodes.size()<=64&&!worker.empty(),"provide 1..64 --node values and --worker");
    require(chunk>0&&timeout>0&&timeout<=3600,"invalid chunk rows or timeout");chunk=std::min(chunk,CLUSTER_MAX_WORDS/(arrays+(mapresult(k)?1:0)));
    uint64_t rows=0;std::vector<std::ifstream> data;for(auto& p:inputs){require(fs::is_regular_file(p),"input must be a regular file");auto bytes=fs::file_size(p);require(bytes%8==0&&bytes<=uint64_t(INT64_MAX),"invalid input file size");if(data.empty())rows=bytes/8;else require(rows==bytes/8,"array length mismatch");data.emplace_back(p,std::ios::binary);require(bool(data.back()),"cannot open input");}
    if(mapresult(k)){output();require(out!=fs::weakly_canonical(fs::absolute(worker)),"output would overwrite worker");for(auto& p:inputs)require(out!=fs::weakly_canonical(fs::absolute(p)),"output would overwrite input");}
    else require(out.empty(),"scalar result is printed to stdout; omit --output");
    for(auto& n:nodes)if(n!="local")require(cluster_safe_remote(n,false)&&cluster_safe_remote(worker.generic_string(),true),"remote workers require an SSH alias and absolute safe POSIX worker path");
    std::vector<Lines> commands;for(auto& n:nodes){if(n=="local")commands.push_back({fs::absolute(worker).string()});else {Lines ssh{"ssh","-T","-o","BatchMode=yes","-o","StrictHostKeyChecking=yes","-o","ConnectTimeout=15","-o","ServerAliveInterval=15","-o","ServerAliveCountMax=3"};if(!sshconfig.empty())append(ssh,{"-F",sshconfig.string()});append(ssh,{n,worker.generic_string()});commands.push_back(std::move(ssh));}}
    Temp tmp(mapresult(k)?out.parent_path():fs::temp_directory_path());auto result=tmp.path/"result";std::ofstream mapped;if(mapresult(k)){mapped.open(result,std::ios::binary);require(bool(mapped),"cannot open map output");}
    uint64_t offset=0,job=0,total=0,sig=cluster_signature(k);
    chunk=std::min(chunk,std::max(uint64_t(1),rows/nodes.size()+(rows%nodes.size()!=0)));
    std::array<char,65536> buf;
    auto transfer=[&](std::istream& from,std::ostream& to,uint64_t count){while(count){auto size=std::min(count,uint64_t(buf.size()));from.read(buf.data(),std::streamsize(size));require(bool(from),"truncated cluster input");to.write(buf.data(),std::streamsize(size));require(bool(to),"cluster output write failed");count-=size;}};
    while(offset<rows){
        struct Job{uint64_t id,n;fs::path in,out;};std::vector<Job> batch;
        for(size_t w=0;w<nodes.size()&&offset<rows;w++){
            uint64_t n=std::min(chunk,rows-offset);Job j{job++,n,tmp.path/("in"+num(w)),tmp.path/("out"+num(w))};std::ofstream f(j.in,std::ios::binary);cluster_put(f,CLUSTER_MAGIC);cluster_put(f,sig);cluster_put(f,n);cluster_put(f,j.id);
            size_t ai=0,si=0;for(auto& a:k.args){if(a.vec)transfer(data[ai++],f,n*8);else cluster_put(f,scalars[si++]);}f.close();require(bool(f),"cannot finish cluster request");batch.push_back(j);offset+=n;
        }
        std::vector<std::future<void>> futures;for(size_t w=0;w<batch.size();w++)futures.push_back(std::async(std::launch::async,[&,w]{cluster_process(commands[w],batch[w].in,batch[w].out,unsigned(timeout));}));
        for(auto& f:futures)f.get();
        for(auto& j:batch){
            uint64_t count=mapresult(k)?j.n:1;
            require(fs::file_size(j.out)==32+count*8,"invalid cluster response size");
            {
                std::ifstream f(j.out,std::ios::binary);
                require(bool(f),"cannot open cluster response");
                require(cluster_get(f)==CLUSTER_MAGIC&&cluster_get(f)==sig&&cluster_get(f)==j.id&&cluster_get(f)==count,"invalid cluster response identity");
                if(mapresult(k))transfer(f,mapped,count*8);else total+=cluster_get(f);
                // Windows does not permit deleting a file opened by ifstream.
                // Close before removal, including when another batch reuses its name.
                f.close();require(bool(f),"cannot close cluster response");
            }
            fs::remove(j.in);fs::remove(j.out);
        }
    }
    if(mapresult(k)){mapped.close();require(bool(mapped),"cannot finish map output");replace_file(result,out);std::cout<<out.string()<<"\n";}else std::cout<<total<<"\n";return 0;
}
}
