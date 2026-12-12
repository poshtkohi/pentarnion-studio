    Value runParallelHistogram(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        if(tasks::holdsGuard())fail("R2702","Release mutex guards before starting a parallel histogram.",span);
        const auto configuration=taskConfiguration(args.size()>2?&args[2]:nullptr,span);
        const auto input=std::make_shared<const std::vector<double>>(numericVector(args[0],span,true));
        const auto edges=std::make_shared<const std::vector<double>>(numericVector(args[1],span,false));
        if(edges->size()<2||std::adjacent_find(edges->begin(),edges->end(),std::greater_equal<double>{})!=edges->end())
            fail("R2020","Histogram edges must be finite and strictly increasing.",span);
        const auto bins=edges->size()-1;
        std::vector<double> counts(bins,0.0);
        if(!input->empty()) {
            const auto capture=captureTaskInvocation();
            const auto group=tasks::Scheduler::instance().makeGroup(configuration.workers);
            const auto available=tasks::Scheduler::instance().workerCount();
            const auto requested=configuration.workers?std::min(available,configuration.workers):available;
            const auto useful=std::min<std::size_t>(64,std::min(input->size(),requested));
            const auto allowed=std::max<std::size_t>(1,options_.maxMatrixElements/bins);
            const auto lanes=std::min(useful,allowed);
            const auto grain=std::max(configuration.grain,(input->size()+lanes-1)/lanes);
            std::vector<std::shared_ptr<ParallelFuture>> partial;
            for(std::size_t first=0;first<input->size();first+=grain) {
                const auto end=std::min(input->size(),first+grain);
                partial.push_back(submitLanguageTask(capture,configuration,group,0,span,{},
                    [input,edges,bins,first,end,span](Evaluator& child){
                        std::vector<double> counts(bins,0.0);
                        for(auto n=first;n<end;++n) {
                            child.tick(span);
                            const auto sample=(*input)[n];
                            if(sample<edges->front()||sample>edges->back())continue;
                            const auto after=std::upper_bound(edges->begin(),edges->end(),sample);
                            const auto bin=std::min(bins-1,static_cast<std::size_t>(after-edges->begin()-1));
                            ++counts[bin];
                        }
                        return child.numericResult(counts,bins,1,1,span);
                    }));
            }
            settleTasks(partial,false,span);
            for(const auto& item:partial) {
                const auto values=readTaskResult(item,span);
                const auto& countsFromWorker=std::get<MatrixValue>(values)->values;
                for(std::size_t n=0;n<bins;++n)counts[n]+=countsFromWorker[n].coefficients()[0];
            }
        }
        const auto included=std::accumulate(counts.begin(),counts.end(),0.0);
        std::vector<double> centers(bins),density(bins);
        for(std::size_t n=0;n<bins;++n) {
            centers[n]=((*edges)[n]+(*edges)[n+1])/2;
            density[n]=included?counts[n]/included/((*edges)[n+1]-(*edges)[n]):0;
        }
        return makeRecord({{"counts",numericResult(counts,bins,1,1,span)},
            {"edges",numericResult(*edges,edges->size(),1,1,span)},{"centers",numericResult(centers,bins,1,1,span)},
            {"density",numericResult(density,bins,1,1,span)},{"included",I(included)},
            {"excluded",I(input->size()-static_cast<std::size_t>(included))}},span);
    }