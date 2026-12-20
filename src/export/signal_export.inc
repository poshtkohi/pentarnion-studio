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
        if((value.text=="fft"||value.text=="ifft")&&!value.children.empty()){
            const auto& input=value.children.front();
            const auto requiresNewTargetAdapter=[](Type type){
                return type==Type::Tensor||type==Type::Element||type==Type::ElementMatrix||
                    type==Type::ElementSeries||type==Type::Pentarnion||type==Type::PentarnionMatrix||
                    type==Type::PentarnionSeries||type==Type::Complex;
            };
            if(requiresNewTargetAdapter(input->type))
                unsupported("The portable Fourier adapter supports the documented real and split-complex arrays; algebra and tensor Fourier transforms require a target adapter.",input->span);
            if(input->type==Type::Record&&input->schema)
                for(const auto& entry:input->schema->fields)
                    if((entry.name=="real"||entry.name=="imag")&&requiresNewTargetAdapter(entry.type))
                        unsupported("Algebra or tensor Fourier spectra require a target adapter.",input->span);
        }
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
