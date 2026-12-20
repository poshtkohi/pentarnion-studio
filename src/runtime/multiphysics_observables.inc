    // Rebuild only the requested support from the immutable model snapshot.
    // No native pointer or mutable solver handle survives a script call.
    Value mpObserve(const std::string& name,const std::vector<Value>& args,const MpFields* opts,SourceSpan span) {
        const auto* root=mpRecord(args[0],"MPSolution-1");
        if (name=="mpbalance") return real(mpGet(root,"balance"),span);
        mpKeys(opts,{"frame"});
        const auto component=mpText(mpGet(root,"component"));
        const auto model=mpRestore(mpRecord(mpGet(root,"support_model"),"MPModel-1"),component,span);
        const auto it=std::find_if(model.components.begin(),model.components.end(),[&](const auto& c){return c.name==component;});
        if (it==model.components.end()) throw std::invalid_argument("Missing solution component.");
        const auto& c=*it;
        if (extraOption(root,"element_orders")) return mpHighObserve(name,args,opts,c,span);
        const auto check=[this,span]{tick(span);};
        auto domain=[&](const MpFields* r) {
            const auto field=mpText(mpGet(r,"field"));
            const auto f=std::find_if(c.fields.begin(),c.fields.end(),[&](const auto& x){return x.name==field;});
            if (f==c.fields.end() || f->width!=1) throw std::invalid_argument("Choose a scalar study field.");
            auto support=mp::domainSupport(c,f->location,f->selection,check);
            const auto xyz=cadTable(mpGet(r,"points"),span);
            if (xyz.rows!=support.points.size() || xyz.cols!=std::size_t(support.dimension))
                throw std::invalid_argument("This field has split contact nodes. Use separate domain fields.");
            if (extraOption(r,"original_order")) {
                // Legacy scalar studies preserve input vertex order. The domain
                // builder numbers by first use. Map its connectivity back once.
                if (support.local.size()!=xyz.rows) throw std::invalid_argument("Unsupported contact or unused nodes.");
                const auto old=support.vertices;
                auto points=support.points;
                auto weights=support.weights;
                for (std::size_t i=0;i<old.size();++i) {
                    support.points[old[i]]=points[i];
                    support.weights[old[i]]=weights[i];
                    support.vertices[i]=support.local[i]=i;
                }
                for (auto& e:support.elements) for (int j=0;j<support.corners;++j)
                    e.cell.nodes[j]=old.at(e.cell.nodes[j]);
            }
            for (std::size_t i=0;i<xyz.rows;++i)
                for (std::size_t j=0;j<xyz.cols;++j)
                    if (xyz.values[i*xyz.cols+j]!=support.points[i][j])
                        throw std::invalid_argument("Different nodal order. Use a domains study for this observable.");
            return support;
        };
        auto read=[&](const MpFields* r,const mp::Domain& dom) {
            const bool frame=extraOption(opts,"frame")!=nullptr;
            const auto a=cadTable(mpGet(r,frame?"samples":"values"),span);
            if (a.rows!=dom.points.size() || !a.cols) throw std::invalid_argument("Invalid result dimensions.");
            const auto k=mpInteger(opts,"frame",1,I(a.cols),span)-1;
            std::vector<double> data(a.rows);
            for (std::size_t i=0;i<a.rows;++i) data[i]=a.values[i*a.cols+k];
            return data;
        };
        const bool jump=name=="mpjump";
        const auto first=jump?mpResult(args[0],mpText(args[1]),span):args[0];
        const auto* main=mpRecord(first,"MPSolution-1");
        const auto volume=domain(main);
        if (name=="mpprobe") {
            const auto points=cadTable(args[1],span);
            const auto d=std::size_t(volume.dimension);
            const bool column=points.cols==1 && points.rows==d;
            if (!points.rows || (!column && points.cols!=d))
                throw std::invalid_argument("Supply one probe point per row in SI coordinates.");
            const auto count=column?std::size_t(1):points.rows;
            const auto a=cadTable(mpGet(main,extraOption(main,"samples")?"samples":"values"),span);
            if (a.rows!=volume.points.size() || !a.cols || count>options_.maxMatrixElements/a.cols ||
                count>50000000/std::max<std::size_t>({1,a.values.size(),volume.elements.size()}))
                throw std::length_error("Probe batch too large. Use fewer query points or frames.");
            std::vector<double> series(a.cols*count);
            for (std::size_t j=0;j<count;++j) {
                mp::Point p{};
                std::copy_n(points.values.begin()+j*d,d,p.begin());
                auto history=mp::probeHistory(volume,a.values,a.cols,p,check);
                for (std::size_t k=0;k<a.cols;++k) series[k*count+j]=history[k];
            }
            return numericResult(series,a.cols,count,1,span);
        }
        auto data=read(main,volume);
        if (name=="mpintegrate") return mp::integrate(volume,data,check);
        if (name=="mpaverage") return mp::average(volume,data,check);
        const auto selection=mpText(args[jump?3:1]);
        const auto s=std::find_if(c.selections.begin(),c.selections.end(),[&](const auto& item){return item.name==selection;});
        if (s==c.selections.end() || (s->entity!=mp::Entity::Interface && s->entity!=mp::Entity::Boundary))
            throw std::invalid_argument("Choose a boundary or interface selection.");
        const auto side=mp::domainSupport(c,s->entity,selection,check);
        if (name=="mpflux") {
            const auto a=cadTable(mpGet(main,"flux"),span);
            if (a.rows!=volume.elements.size() || a.cols!=std::size_t(volume.dimension))
                throw std::invalid_argument("Expected one vector of cell flux per element.");
            std::vector<mp::Point> flux(a.rows);
            for (std::size_t i=0;i<a.rows;++i) std::copy_n(a.values.data()+i*a.cols,a.cols,flux[i].begin());
            return mp::outwardFlux(volume,side,flux,check);
        }
        std::vector<double> values;
        if (jump) {
            const auto second=mpResult(args[0],mpText(args[2]),span);
            const auto* other=mpRecord(second,"MPSolution-1");
            mp::scaleToSI(mpText(mpGet(main,"unit")),mpText(mpGet(other,"unit")));
            const auto b=domain(other);
            values=mp::jump(volume,b,side,data,read(other,b),check);
        } else values=mp::trace(volume,side,data,check);
        return numericResult(values,values.size(),1,1,span);
    }
