#pragma once
#include "builtins.hpp"
namespace av {
// Explicit generic specializations are expanded before ordinary type checking.
// The regular compiler proves every instantiated body; no runtime dispatch.
inline std::vector<Tok> specialize_generics(const std::vector<Tok>& input){
    bool has_template=false;for(size_t i=0;i+2<input.size();++i)if(input[i].v=="fn"&&input[i+2].v=="["){has_template=true;break;}
    if(!has_template)return input;
    struct Template{Lines params;std::vector<Tok> body;};
    std::map<S,Template> templates;std::set<S> declarations,used;
    std::vector<Tok> out;
    for(auto& t:input)if(ident(t.v))used.insert(t.v);
    for(size_t i=0;i+1<input.size();){
        size_t start=i;auto kind=input.at(i).v;
        require(is(kind,{"fn","struct","task"}),location(input.at(i))+"expected function, task or struct declaration");
        S name=input.at(i+1).v;require(ident(name),location(input.at(i+1))+"expected declaration name");
        require(declarations.insert(name).second,location(input.at(i+1))+"duplicate declaration "+name);
        i+=2;Lines params;
        if(kind=="fn"&&input.at(i).v=="["){
            ++i;while(true){
                auto t=input.at(i++);require(ident(t.v)&&!types.count(t.v)&&!builtins.count(t.v)&&!is(t.v,{"fn","struct","task","let","var","return","if","else","while","for","in","range","true","false","import","break","continue"}),location(t)+"invalid type parameter");
                require(std::find(params.begin(),params.end(),t.v)==params.end(),"duplicate type parameter "+t.v);
                params.push_back(t.v);require(params.size()<=4,"at most four generic type parameters");
                if(input.at(i).v=="]"){++i;break;}require(input.at(i++).v==",","expected ',' or ']' in type parameters");
            }
        }
        size_t after_params=i;
        while(input.at(i).v!="{"&&input.at(i).v!="<eof>")++i;
        require(input.at(i).v=="{",location(input.at(i))+"expected declaration body");
        size_t depth=1;++i;
        while(depth){auto t=input.at(i++);require(t.v!="<eof>",location(t)+"unclosed declaration");if(t.v=="{")++depth;else if(t.v=="}")--depth;}
        if(params.empty())out.insert(out.end(),input.begin()+start,input.begin()+i);
        else{
            require(name!="main"&&!builtins.count(name)&&!types.count(name),"invalid generic function name "+name);
            Template spec{params,{input[start],input[start+1]}};
            spec.body.insert(spec.body.end(),input.begin()+after_params,input.begin()+i);
            templates.emplace(name,std::move(spec));
        }
    }
    if(templates.empty()){out.push_back(input.back());return out;}
    std::map<std::pair<S,Lines>,S> cache;
    size_t expansions=0;std::vector<Tok> expanded;expanded.reserve(out.size());
    for(size_t i=0;i<out.size();++i){
        auto it=templates.find(out[i].v);
        if(it==templates.end()||i+1>=out.size()||out[i+1].v!="["){expanded.push_back(out[i]);continue;}
        size_t end=i+2;Lines args;
        while(true){
            require(end<out.size()&&ident(out[end].v),location(out[i])+"expected concrete type in specialization");
            S arg=out[end++].v;require((types.count(arg)&&arg!="void")||declarations.count(arg),"unknown generic type "+arg);
            args.push_back(arg);require(args.size()<=4,"too many generic type arguments");
            require(end<out.size(),"unclosed generic specialization");
            if(out[end].v=="]"){++end;break;}require(out[end++].v==",","expected ',' or ']' in generic specialization");
        }
        require(end<out.size()&&out[end].v=="(",location(out[i])+"generic specialization must be called");
        require(args.size()==it->second.params.size(),"wrong number of generic type arguments for "+it->first);
        auto key=std::make_pair(it->first,args);auto found=cache.find(key);
        if(found==cache.end()){
            require(cache.size()<128,"generic specialization limit (128) exceeded");
            S name;do{name="aev_specialization_"+num(++expansions);}while(used.count(name));used.insert(name);
            found=cache.emplace(key,name).first;auto body=it->second.body;body[1].v=name;
            for(size_t k=2;k<body.size();++k)for(size_t n=0;n<args.size();++n)if(body[k].v==it->second.params[n]){body[k].v=args[n];break;}
            require(out.size()+body.size()<MAX_TOKENS,"generic expansion exceeds project token limit");
            out.insert(out.end(),body.begin(),body.end());
        }
        auto call=out[i];call.v=found->second;expanded.push_back(std::move(call));i=end-1;
    }
    expanded.push_back(input.back());return expanded;
}
}
