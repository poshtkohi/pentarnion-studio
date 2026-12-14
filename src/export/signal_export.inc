    std::optional<std::string> portableSignal(const Expr& value){
        static const std::map<std::string,std::set<std::string>> optionKeys{
            {"fft",{"nfft","axis"}},{"ifft",{"nfft","axis"}},
            {"autocorr",{"max_lag","demean"}},
            {"pwelch",{"fs","segment","overlap","demean","detrend","nfft","window","sides"}}
        };
        static const std::set<std::string> summaries{"variance","stddev","covariance","quantile","histogram"};
        const auto info=optionKeys.find(value.text);
        if(info==optionKeys.end()&&!summaries.contains(value.text))return std::nullopt;
        if(value.text=="ifft"&&(value.children.empty()||value.children.front()->type!=Type::Record))
            unsupported("Portable inverse FFT requires a checked split-complex real/imag record.",value.span);
        if(info!=optionKeys.end()&&value.children.size()>=2&&value.children[1]->type==Type::Record){
            const auto& options=value.children[1];
            if(!options->schema)unsupported("Portable signal options require a checked record.",options->span);
            for(const auto& field:options->schema->fields)
                if(!info->second.contains(field.name))
                    unsupported("No sequential "+value.text+" target mapping for option "+field.name+".",options->span);
        }
        std::vector<std::string> args{q(value.text)};
        for(const auto& child:value.children)args.push_back(expression(child));
        return helper("signal",args);
    }
