#pragma once
// Included after the native process and temporary-directory helpers.
namespace av {
inline bool package_name(const S& n){return !n.empty()&&n.size()<=64&&alpha(n[0])&&std::all_of(n.begin(),n.end(),[](char c){return alpha(c)||digit(c)||c=='-';});}
inline void package_manifest(const fs::path& root){
    auto p=root/"aevrix.pkg";require(fs::is_regular_file(p)&&!fs::is_symlink(p),"not an Aevrix package project; run aevc pkg init NAME");
    S data=read(p,1024);require(data.rfind("aevrix-package-v1\nname=",0)==0&&data.back()=='\n'&&package_name(data.substr(23,data.size()-24)),"invalid aevrix.pkg manifest");
}
inline void package_help(){
    std::cout<<"aevc pkg init NAME                 Create main.aev and aevrix.pkg here\n"
             <<"aevc pkg add NAME PATH/ENTRY.aev   Vendor a local declaration-only dependency\n"
             <<"aevc pkg list                      List vendored dependency imports\n"
             <<"aevc pkg remove NAME               Remove one vendored dependency\n"
             <<"aevc pkg check | build | run       Work with main.aev; build/run accept normal flags\n";
}
inline int package_main(int argc,char** argv){
    if(argc==2||(argc==3&&is(S(argv[2]),{"--help","help"}))){package_help();return 0;}
    S command=argv[2];auto root=fs::canonical(fs::current_path()),packages=root/"packages";
    if(command=="init"){
        require(argc==4&&package_name(argv[3]),"pkg init requires a valid project name");
        require(!fs::exists(fs::symlink_status(root/"aevrix.pkg"))&&!fs::exists(fs::symlink_status(root/"main.aev")),"project files already exist");
        Temp tmp(root);write(tmp.path/"aevrix.pkg","aevrix-package-v1\nname="+S(argv[3])+"\n");write(tmp.path/"main.aev","print(\"Hello, "+S(argv[3])+"!\")\n");
        fs::copy_file(tmp.path/"main.aev",root/"main.aev");try{fs::copy_file(tmp.path/"aevrix.pkg",root/"aevrix.pkg");}catch(...){fs::remove(root/"main.aev");throw;}
        std::cout<<"Created "<<argv[3]<<"; run aevc pkg run\n";return 0;
    }
    package_manifest(root);
    if(is(command,{"check","build","run"})){
        Lines cmd{argv[0],command,(root/"main.aev").string()};for(int i=3;i<argc;++i)cmd.push_back(argv[i]);return execute(cmd);
    }
    require(!fs::is_symlink(fs::symlink_status(packages)),"packages must not be a symbolic link");
    if(command=="list"){
        require(argc==3,"pkg list takes no arguments");Lines imports;
        if(fs::is_directory(packages))for(auto& it:fs::directory_iterator(packages)){
            auto p=it.path(),marker=p/".aevrix-entry";
            if(!it.is_directory()||it.is_symlink()||!fs::is_regular_file(marker)||fs::is_symlink(marker))continue;
            S entry=read(marker,1024);require(!entry.empty()&&entry.back()=='\n',"invalid package entry marker");entry.pop_back();
            auto rel=fs::u8path(entry);require(!rel.has_parent_path()&&rel.extension()==".aev"&&fs::is_regular_file(p/rel),"invalid vendored entry "+entry);
            imports.push_back("import "+S("\"packages/")+p.filename().generic_string()+"/"+entry+"\"");
        }
        std::sort(imports.begin(),imports.end());for(auto& x:imports)std::cout<<x<<"\n";return 0;
    }
    require(is(command,{"add","remove"}),"unknown package command "+command);
    require(argc==(command=="add"?5:4)&&package_name(argv[3]),"invalid package name or arguments");auto dest=packages/argv[3];
    if(command=="remove"){
        require(!fs::is_symlink(dest)&&fs::is_directory(dest)&&fs::is_regular_file(dest/".aevrix-entry")&&!fs::is_symlink(dest/".aevrix-entry"),"not a managed vendored package");
        fs::remove_all(dest);std::cout<<"Removed "<<argv[3]<<"; remove its imports from your code\n";return 0;
    }
    require(!fs::exists(fs::symlink_status(dest)),"package already exists; remove it before replacing");
    auto entry=fs::canonical(fs::u8path(argv[4])),source_root=entry.parent_path();
    auto project=load_project(entry,false);require(project.kind=="fn","packages must contain general declarations, not kernels");
    // Parse the declaration graph with a synthetic main, which rejects a
    // dependency defining its own main or producing invalid concrete code.
    auto tokens=project.tokens;tokens.pop_back();auto t=project.tokens.back();
    for(auto v:{"fn","main","(",")","{","}"})tokens.push_back({v,t.source,t.line,t.col});tokens.push_back(t);
    auto expanded=specialize_generics(tokens);General(expanded).generate("");
    fs::create_directories(packages);Temp staging(packages);
    for(auto& path:project.files){
        auto rel=path.lexically_relative(source_root);auto out=staging.path/rel;fs::create_directories(out.parent_path());fs::copy_file(path,out);
    }
    S filename=entry.filename().generic_string();
    require(filename.find_first_of("\r\n\"\\")==S::npos,"unsupported entry filename");
    auto staged=load_project(staging.path/filename,false);require(staged.files.size()==project.files.size(),"package dependency closure changed during copy");
    write(staging.path/".aevrix-entry",filename+"\n");
    require(!fs::exists(fs::symlink_status(dest)),"package already exists");fs::rename(staging.path,dest);
    std::cout<<"Vendored "<<project.files.size()<<" source file(s)\nimport \"packages/"<<argv[3]<<"/"<<filename<<"\"\n";return 0;
}
}
