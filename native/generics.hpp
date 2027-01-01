#pragma once
#include "builtins.hpp"
namespace av {
// Monomorphize explicit generic functions and value records before normal
// checking. Record dependencies precede their by-value consumers; recursive
// record layouts are rejected, while recursive functions use a cached symbol.
inline std::vector<Tok> specialize_generics(const std::vector<Tok>& input){
    bool any=false;for(size_t i=0;i+2<input.size();++i)if(is(input[i].v,{"fn","struct"})&&input[i+2].v=="["){any=true;break;}
    if(!any)return input;
    struct Template{Lines params;std::vector<Tok> body;bool record;};
    using Key=std::pair<S,Lines>;
    std::map<S,Template> templates;std::set<S> declarations,record_types,used;
    std::vector<std::vector<Tok>> plain_records,plain_functions;
    for(auto& t:input)if(ident(t.v))used.insert(t.v);
    for(size_t i=0;i+1<input.size();){
        size_t start=i;S kind=input.at(i).v;
        require(is(kind,{"fn","struct","task"}),location(input.at(i))+"expected function, task or struct declaration");
        S name=input.at(i+1).v;require(ident(name),location(input.at(i+1))+"expected declaration name");
        require(declarations.insert(name).second,location(input.at(i+1))+"duplicate declaration "+name);
        i+=2;Lines params;
        if(is(kind,{"fn","struct"})&&input.at(i).v=="["){
            ++i;while(true){
                auto t=input.at(i++);require(ident(t.v)&&!types.count(t.v)&&!builtins.count(t.v)&&!is(t.v,{"fn","struct","class","task","let","var","return","if","else","while","for","in","range","true","false","import","break","continue"}),location(t)+"invalid type parameter");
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
        if(params.empty()){
            std::vector<Tok> body(input.begin()+start,input.begin()+i);
            if(kind=="struct"){plain_records.push_back(std::move(body));record_types.insert(name);}
            else plain_functions.push_back(std::move(body));
        }else{
            require(name!="main"&&!builtins.count(name)&&!types.count(name),"invalid generic declaration name "+name);
            Template spec{params,{input[start],input[start+1]},kind=="struct"};
            spec.body.insert(spec.body.end(),input.begin()+after_params,input.begin()+i);
            templates.emplace(name,std::move(spec));
        }
    }
    std::map<Key,S> cache;std::set<Key> active_records;
    std::vector<Tok> records,functions;
    size_t expansions=0,expanded_tokens=0;
    auto append_checked=[&](std::vector<Tok>& dst,const std::vector<Tok>& v){
        require(v.size()<=MAX_TOKENS-expanded_tokens,"generic expansion exceeds project token limit");expanded_tokens+=v.size();dst.insert(dst.end(),v.begin(),v.end());
    };
    std::function<S(const S&,const Lines&,size_t)> instantiate;
    std::function<S(const std::vector<Tok>&,size_t&,size_t)> parse_type;
    std::function<std::vector<Tok>(const std::vector<Tok>&,size_t)> rewrite;
    parse_type=[&](const std::vector<Tok>& body,size_t& pos,size_t level)->S{
        require(level<32&&pos<body.size()&&ident(body[pos].v),"expected concrete type in specialization");
        S name=body[pos++].v;
        auto it=templates.find(name);
        if(it!=templates.end()){
            require(it->second.record&&pos<body.size()&&body[pos++].v=="[","expected concrete record type "+name);
            Lines args;
            while(true){args.push_back(parse_type(body,pos,level+1));require(args.size()<=4&&pos<body.size(),"unclosed generic specialization");if(body[pos].v=="]"){++pos;break;}require(body[pos++].v==",","expected ',' or ']' in generic specialization");}
            return instantiate(name,args,level+1);
        }
        require((types.count(name)&&name!="void")||record_types.count(name),"unknown generic type "+name);return name;
    };
    rewrite=[&](const std::vector<Tok>& body,size_t level){
        require(level<32,"generic specialization nesting exceeds limit");std::vector<Tok> result;
        for(size_t i=0;i<body.size();++i){
            auto it=templates.find(body[i].v);
            if(it==templates.end()||i+1>=body.size()||body[i+1].v!="["){result.push_back(body[i]);continue;}
            size_t end=i+2;Lines args;
            while(true){args.push_back(parse_type(body,end,level+1));require(args.size()<=4&&end<body.size(),"unclosed generic specialization");if(body[end].v=="]"){++end;break;}require(body[end++].v==",","expected ',' or ']' in generic specialization");}
            if(!it->second.record)require(end<body.size()&&body[end].v=="(",location(body[i])+"generic specialization must be called");
            auto t=body[i];t.v=instantiate(it->first,args,level+1);result.push_back(std::move(t));i=end-1;
        }
        return result;
    };
    instantiate=[&](const S& name,const Lines& args,size_t level)->S{
        require(level<32,"generic specialization nesting exceeds limit");const auto& spec=templates.at(name);
        require(args.size()==spec.params.size(),"wrong number of generic type arguments for "+name);
        Key key{name,args};require(!active_records.count(key),"recursive generic record "+name);
        auto found=cache.find(key);if(found!=cache.end())return found->second;
        require(cache.size()<128,"generic specialization limit (128) exceeded");
        S symbol;do{symbol="aev_specialization_"+num(++expansions);}while(used.count(symbol));used.insert(symbol);
        cache.emplace(key,symbol);
        if(spec.record){active_records.insert(key);record_types.insert(symbol);}
        auto body=spec.body;body[1].v=symbol;
        for(size_t k=2;k<body.size();++k)for(size_t n=0;n<args.size();++n)if(body[k].v==spec.params[n]){body[k].v=args[n];break;}
        auto expanded=rewrite(body,level);append_checked(spec.record?records:functions,expanded);if(spec.record)active_records.erase(key);return symbol;
    };
    for(auto& body:plain_records){auto r=rewrite(body,0);append_checked(records,r);}
    for(auto& body:plain_functions){auto r=rewrite(body,0);append_checked(functions,r);}
    records.insert(records.end(),functions.begin(),functions.end());records.push_back(input.back());return records;
}
}
