#pragma once
#include "core.hpp"
#include <csignal>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif
namespace av {
#ifdef _WIN32
using Sock=SOCKET;
constexpr Sock bad_sock=INVALID_SOCKET;
inline void sock_close(Sock s){closesocket(s);}
#else
using Sock=int;
constexpr Sock bad_sock=-1;
inline void sock_close(Sock s){close(s);}
#endif
struct SocketLease{Sock s;~SocketLease(){if(s!=bad_sock)sock_close(s);}};
inline bool send_all(Sock s,const S& data){size_t i=0;while(i<data.size()){int n=send(s,data.data()+i,(int)std::min<size_t>(data.size()-i,65536),0);if(n<=0)return false;i+=size_t(n);}return true;}
inline int docs_main(int argc,char** argv){
    unsigned port=8095;fs::path location="website";
    for(int i=2;i<argc;i++){S v=argv[i];if(v=="--help"||v=="-h"){std::cout<<"aevc docs [--port 8095] [--root website]\n";return 0;}require(i+1<argc,"missing docs option value");S x=argv[++i];if(v=="--port"){auto r=std::from_chars(x.data(),x.data()+x.size(),port);require(r.ec==std::errc()&&r.ptr==x.data()+x.size()&&port<=65535,"port must be 0..65535");}else if(v=="--root")location=fs::u8path(x);else throw Error("unknown docs option "+v);}
    location=fs::canonical(location);require(fs::is_regular_file(location/"index.html"),"documentation directory has no index.html");
    const std::map<S,S> m={{"/index.html","text/html; charset=utf-8"},{"/styles.css","text/css; charset=utf-8"},{"/app.js","application/javascript; charset=utf-8"},{"/benchmark.json","application/json"},{"/qualification.json","application/json"},{"/LICENSE.txt","text/plain; charset=utf-8"},{"/DEPLOY.txt","text/plain; charset=utf-8"},{"/SHA256SUMS.txt","text/plain; charset=utf-8"},
        {"/404.html","text/html; charset=utf-8"},{"/assets/site.css","text/css; charset=utf-8"},{"/assets/site.js","application/javascript; charset=utf-8"},{"/assets/favicon.png","image/png"},
        {"/ai/index.html","text/html; charset=utf-8"},{"/language/index.html","text/html; charset=utf-8"},{"/performance/index.html","text/html; charset=utf-8"},{"/ecosystem/index.html","text/html; charset=utf-8"},{"/download/index.html","text/html; charset=utf-8"},
        {"/docs/index.html","text/html; charset=utf-8"},{"/docs/styles.css","text/css; charset=utf-8"},{"/docs/app.js","application/javascript; charset=utf-8"},{"/docs/benchmark.json","application/json"},{"/docs/qualification.json","application/json"},{"/docs/LICENSE.txt","text/plain; charset=utf-8"},
        {"/data/benchmark.json","application/json"},{"/data/frontend-benchmarks.json","application/json"},{"/data/qualification.json","application/json"},{"/data/CHANGELOG.md","text/plain; charset=utf-8"},
        {"/downloads/Aevrix-1.0.0-source.zip","application/zip"},{"/downloads/Aevrix-1.0.0-GA-Candidate.zip","application/zip"},{"/downloads/Aevrix-1.0.0.zip","application/zip"},{"/downloads/SHA256SUMS.txt","text/plain; charset=utf-8"}};
#ifdef _WIN32
    WSADATA w;require(WSAStartup(MAKEWORD(2,2),&w)==0,"Winsock initialization failed");struct Wsa{~Wsa(){WSACleanup();}} wsa;
#else
    std::signal(SIGPIPE,SIG_IGN);
#endif
    SocketLease server{socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)};require(server.s!=bad_sock,"cannot create docs socket");
#ifdef _WIN32
    BOOL yes=TRUE;setsockopt(server.s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(const char*)&yes,sizeof yes);
#else
    int yes=1;setsockopt(server.s,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
#endif
    sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    require(bind(server.s,(sockaddr*)&a,sizeof a)==0,"docs port unavailable; choose --port");require(listen(server.s,16)==0,"cannot listen");
#ifdef _WIN32
    int alen=sizeof a;
#else
    socklen_t alen=sizeof a;
#endif
    require(getsockname(server.s,(sockaddr*)&a,&alen)==0,"could not determine docs port");
    std::cout<<"Aevrix documentation: http://127.0.0.1:"<<ntohs(a.sin_port)<<" (Ctrl+C to stop)\n"<<std::flush;
    for(;;){
        SocketLease client{accept(server.s,nullptr,nullptr)};if(client.s==bad_sock)continue;
#ifdef _WIN32
        DWORD timeout=2500;setsockopt(client.s,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof timeout);setsockopt(client.s,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof timeout);
#else
        timeval timeout{2,500000};setsockopt(client.s,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);setsockopt(client.s,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
#endif
        S req;char b[1024];while(req.size()<8192&&req.find("\r\n\r\n")==S::npos){int n=recv(client.s,b,sizeof b,0);if(n<=0)break;req.append(b,n);}
        S status="400 Bad Request",content="Bad request\n",type="text/plain; charset=utf-8",method,path,version;std::istringstream first(req.substr(0,req.find("\r\n")));first>>method>>path>>version;
        if(req.size()<=8192&&req.find("\r\n\r\n")!=S::npos&&is(method,{"GET","HEAD"})&&is(version,{"HTTP/1.0","HTTP/1.1"})){
            auto q=path.find('?');if(q!=S::npos)path.resize(q);if(!path.empty()&&path.back()=='/')path+="index.html";
            auto it=m.find(path);if(it!=m.end()){
                try{auto p=fs::canonical(location/path.substr(1));auto rel=p.lexically_relative(location);require(!rel.empty()&&!rel.is_absolute()&&*rel.begin()!=".."&&fs::is_regular_file(p),"path outside documentation directory");content=read(p,MAX_C);status="200 OK";type=it->second;}
                catch(...){status="404 Not Found";content="Not found\n";}
            }else{status="404 Not Found";content="Not found\n";}
        }else if(!method.empty()&&!is(method,{"GET","HEAD"})){status="405 Method Not Allowed";content="Method not allowed\n";}
        S header="HTTP/1.1 "+status+"\r\nContent-Type: "+type+"\r\nContent-Length: "+num(content.size())+"\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\n\r\n";
        if(send_all(client.s,header)&&method!="HEAD")send_all(client.s,content);
    }
}
}
