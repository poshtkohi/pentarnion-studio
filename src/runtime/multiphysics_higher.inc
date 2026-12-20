    mp::Space mpFieldSpace(const MpFields* r,const mp::Component& c,SourceSpan span) {
        const auto key=mpText(mpGet(r,"field"));
        const auto field=std::find_if(c.fields.begin(),c.fields.end(),[&](const auto& f){return f.name==key;});
        if (field==c.fields.end()) throw std::invalid_argument("Missing high-order field.");
        const auto check=[this,span]{tick(span);};
        const auto domain=mp::domainSupport(c,field->location,field->selection,check);
        const auto v=cadTable(mpGet(r,"element_orders"),span);
        if (v.cols!=1 || v.rows!=domain.elements.size()) throw std::invalid_argument("Invalid element orders.");
        std::vector<int> orders;
        for (double x:v.values) {
            if (x!=1 && x!=2) throw std::invalid_argument("Unsupported order.");
            orders.push_back(int(x));
        }
        return mp::buildSpace(c,domain,orders,check);
    }
    mp::Space mpReportSpace(const MpFields* r,SourceSpan span) {
        const auto component=mpText(mpGet(r,"component"));
        const auto model=mpRestore(mpRecord(mpGet(r,"support_model"),"MPModel-1"),component,span);
        for (const auto& c:model.components) if (c.name==component) return mpFieldSpace(r,c,span);
        throw std::invalid_argument("Missing result component.");
    }
    void mpAdaptiveReport(MpFields& result,const mp::AdaptiveStudy& run,SourceSpan span) {
        std::vector<double> log,levels;
        for (const auto& a:run.changes) log.insert(log.end(),{a.time,double(a.before),double(a.after),
            double(a.oldDofs),double(a.newDofs),double(a.marked)});
        if (!log.empty()) result["adapt_history"]=numericResult(log,run.changes.size(),6,1,span);
        for (const auto& h:run.hp) levels.insert(levels.end(),{double(levels.size()/6+1),
            double(h.linear),double(h.quadratic),double(h.split),double(h.raised),h.goal});
        if (!levels.empty()) result["hp_history"]=numericResult(levels,run.hp.size(),6,1,span);
        const auto& goal=run.goalIndicators;
        if (!goal.empty()) result["goal_indicators"]=numericResult(goal,goal.size(),1,1,span);
    }
    Value mpHighObserve(const std::string& name,const std::vector<Value>& args,
                        const MpFields* opts,const mp::Component& c,SourceSpan span) {
        const auto check=[this,span]{tick(span);};
        const bool jump=name=="mpjump";
        const auto v=jump?mpResult(args[0],mpText(args[1]),span):args[0];
        const auto* main=mpRecord(v,"MPSolution-1");
        const auto volume=mpFieldSpace(main,c,span);
        auto read=[&](const MpFields* r,const mp::Space& space) {
            if (mpInteger(r,"width",1,16,span)!=1) throw std::invalid_argument("Choose a scalar study field.");
            const auto a=cadTable(mpGet(r,extraOption(opts,"frame")?"samples":"values"),span);
            if (a.rows!=space.points.size() || !a.cols) throw std::invalid_argument("Inconsistent solution dimensions.");
            const auto k=mpInteger(opts,"frame",1,I(a.cols),span)-1;
            std::vector<double> data(a.rows);
            for (std::size_t i=0;i<a.rows;++i) data[i]=a.values[i*a.cols+k];
            return data;
        };
        if (name=="mpprobe") {
            const auto pts=cadTable(args[1],span);
            const auto d=std::size_t(volume.domain.dimension);
            const bool col=pts.cols==1 && pts.rows==d;
            if (!pts.rows || (!col && pts.cols!=d) || mpInteger(main,"width",1,16,span)!=1)
                throw std::invalid_argument("Use a scalar field and one probe point per row.");
            const auto count=col?std::size_t(1):pts.rows;
            const auto a=cadTable(mpGet(main,extraOption(main,"samples")?"samples":"values"),span);
            if (!a.cols || a.rows!=volume.points.size() || count>options_.maxMatrixElements/a.cols ||
                count>50000000/std::max<std::size_t>({1,a.values.size(),volume.elements.size()}))
                throw std::length_error("Invalid or oversized probe batch.");
            std::vector<double> out(count*a.cols);
            for (std::size_t i=0;i<count;++i) {
                mp::Point x{};
                std::copy_n(pts.values.begin()+i*d,d,x.begin());
                const auto data=mp::probeSeries(volume,a.values,a.cols,x,check);
                for (std::size_t j=0;j<a.cols;++j) out[j*count+i]=data.at(j);
            }
            return numericResult(out,a.cols,count,1,span);
        }
        const auto data=read(main,volume);
        if (name=="mpintegrate") return mp::integrate(volume,data,check);
        if (name=="mpaverage") return mp::average(volume,data,check);
        const auto selection=mpText(args[jump?3:1]);
        const auto s=std::find_if(c.selections.begin(),c.selections.end(),[&](const auto& x){return x.name==selection;});
        if (s==c.selections.end() || (s->entity!=mp::Entity::Interface && s->entity!=mp::Entity::Boundary))
            throw std::invalid_argument("Choose a boundary or interface selection.");
        const auto side=mp::domainSupport(c,s->entity,selection,check);
        if (name=="mpflux") {
            const auto a=cadTable(mpGet(main,"face_flux"),span);
            if (a.rows!=volume.elements.size() || a.cols!=std::size_t(volume.domain.corners))
                throw std::invalid_argument("Expected one integrated outward flux per cell facet.");
            std::vector<std::array<double,4>> flux(a.rows);
            for (std::size_t i=0;i<a.rows;++i) std::copy_n(a.values.data()+i*a.cols,a.cols,flux[i].begin());
            return mp::spaceFlux(volume.domain,side,flux,check);
        }
        std::vector<double> out;
        if (jump) {
            const auto second=mpResult(args[0],mpText(args[2]),span);
            const auto* other=mpRecord(second,"MPSolution-1");
            mp::scaleToSI(mpText(mpGet(main,"unit")),mpText(mpGet(other,"unit")));
            const auto b=mpFieldSpace(other,c,span);
            const auto right=read(other,b);
            // Validate distinct owners and matching supports before sampling edge DOFs.
            mp::jump(volume.domain,b.domain,side,std::span(data).first(volume.domain.points.size()),
                     std::span(right).first(b.domain.points.size()),check);
            const bool edges=volume.order>1 || b.order>1;
            out=mp::traceSpace(volume,side,data,edges,check);
            const auto q=mp::traceSpace(b,side,right,edges,check);
            for (std::size_t j=0;j<out.size();++j) out[j]-=q.at(j);
        } else out=mp::traceSpace(volume,side,data,volume.order>1,check);
        return numericResult(out,out.size(),1,1,span);
    }
    void mpPlotSpace(const MpFields* record,const cad::Table& values,std::size_t column,SourceSpan span) {
        const auto space=mpReportSpace(record,span);
        if (values.rows!=space.points.size()) throw std::invalid_argument("Invalid high-order plot data.");
        std::vector<double> field(values.rows);
        for (std::size_t i=0;i<field.size();++i) field[i]=values.values[i*values.cols+column];
        auto out=mp::sampleSpace(space,field,[&]{tick(span);});
        reservePlotPoints(out.points.size(),span);
        PlotMesh plot;
        plot.label=mpText(mpGet(record,"field"))+" ("+mpText(mpGet(record,"unit"))+")";
        for (const auto& p:out.points) plot.points.push_back(p);
        plot.scalars=std::move(out.values);
        for (const auto& t:out.faces) plot.triangles.push_back({std::uint32_t(t[0]),std::uint32_t(t[1]),std::uint32_t(t[2])});
        for (const auto& s:out.lines) plot.segments.push_back({std::uint32_t(s[0]),std::uint32_t(s[1])});
        auto action=figureAction(FigureActionKind::Plot,span);
        action.dimensions=space.domain.dimension;
        action.axes={-1,-1,-1};
        action.mesh=std::move(plot);
        result_.figureActions.push_back(std::move(action));
    }
