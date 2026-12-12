using SymbolicData=detail::SymbolicData;
using SymbolicValue=detail::SymbolicValue;

std::string symbolicIdentifier() {
    static const auto prefix="__ps"+std::to_string(
        static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count()))+"_";
    static std::atomic_uint64_t serial{0};
    return prefix+std::to_string(++serial);
}

std::string symbolicReplaceNames(std::string_view expression,const std::map<std::string,std::string>& names,
                                 std::set<std::string>* referenced=nullptr) {
    std::string output;
    for(std::size_t at=0;at<expression.size();) {
        const auto c=static_cast<unsigned char>(expression[at]);
        if(std::isdigit(c)||(c=='.'&&at+1<expression.size()&&
           std::isdigit(static_cast<unsigned char>(expression[at+1])))) {
            const auto begin=at++;
            while(at<expression.size()&&(std::isdigit(static_cast<unsigned char>(expression[at]))||expression[at]=='.'))++at;
            if(at<expression.size()&&(expression[at]=='e'||expression[at]=='E')) {
                ++at;
                if(at<expression.size()&&(expression[at]=='+'||expression[at]=='-'))++at;
                while(at<expression.size()&&std::isdigit(static_cast<unsigned char>(expression[at])))++at;
            }
            output+=expression.substr(begin,at-begin);
            continue;
        }
        const auto first=language::identifierStartBytes(expression,at);
        if(!first){output+=expression[at++];continue;}
        const auto begin=at;
        at+=first;
        while(const auto length=language::identifierContinueBytes(expression,at))at+=length;
        const std::string token(expression.substr(begin,at-begin));
        if(const auto it=names.find(token);it!=names.end()) {
            output+=it->second;
            if(referenced)referenced->insert(it->first);
        } else output+=token;
    }
    return output;
}

std::string symbolicValueText(const SymbolicData& value,const std::vector<std::string>& entries,bool typeset=false) {
    if(value.type==Type::Symbolic||language::precisionScalarType(value.type))return entries.empty()?"":entries.front();
    if(value.type==Type::SymbolicEquation&&entries.size()==2)return entries[0]+" = "+entries[1];
    if(value.type==Type::SymbolicChart)return "Symbolic coordinate chart ("+value.metadata.value("kind",std::string("custom"))+")";
    std::string text;
    if(value.type==Type::SymbolicModel) {
        const auto states=value.metadata.value("states",std::vector<std::string>{});
        const auto differential=[](const std::string& name) {
            return name.size()==1?"d"+name:"d("+name+")";
        };
        const auto time=typeset?symbolicReplaceNames(value.metadata.at("time").get<std::string>(),value.names):std::string();
        for(std::size_t i=0;i<entries.size()&&i<states.size();++i) {
            if(i)text+='\n';
            const auto state=symbolicReplaceNames(states[i],value.names);
            text+=(typeset?differential(state)+"/"+differential(time):state+"'")+" = "+entries[i];
        }
        return text;
    }
    if(value.type==Type::SymbolicElement) {
        const auto basis=value.algebra?value.algebra->basis():std::vector<std::string>{"1","i","j","k","ell"};
        for(std::size_t i=0;i<entries.size()&&i<basis.size();++i) {
            if(entries[i]=="0")continue;
            if(!text.empty())text+=" + ";
            if(basis[i]=="1")text+=entries[i];
            else text+="("+entries[i]+")*"+basis[i];
        }
        return text.empty()?"0":text;
    }
    text="[";
    for(std::size_t i=0;i<entries.size();++i) {
        if(i)text+=value.columns&&i%value.columns==0?"; ":", ";
        text+=entries[i];
    }
    return text+"]";
}

std::string symbolicPlain(const SymbolicData& value) {
    std::vector<std::string> entries;
    entries.reserve(value.entries.size());
    for(const auto& entry:value.entries)entries.push_back(symbolicReplaceNames(entry,value.names));
    return symbolicValueText(value,entries);
}
