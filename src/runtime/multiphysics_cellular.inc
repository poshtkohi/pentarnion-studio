    mp::scene::Mesh mpCellMesh(const Value& grid,SourceSpan span) {
        auto raw=mpGrid(grid,span);
        if(!raw.midpoints.empty()) throw std::invalid_argument("Use straight elements for cellular studies.");
        mp::scene::Mesh m;
        m.dimension=raw.dimension;
        m.points=std::move(raw.vertices);
        for(const auto& c:raw.cells) {m.cells.push_back(c.nodes); m.regions.push_back(c.tag);}
        for(const auto& f:raw.boundary) {m.faces.push_back(f.nodes); m.tags.push_back(f.tag);}
        return m;
    }
    // This is the only bridge to Studio values. The native solvers neither
    // interpret scripts nor own the CAD, drawing or workspace state.
    Value mpCellular(const std::string& command,const Value& grid,const Value& mode,
                     const MpFields* options,SourceSpan span) {
        mp::cell::Input in;
        in.mode=mpText(mode);
        const auto expected=command=="mpions"?mp::cell::Family::ions:
                            command=="mpmembrane"?mp::cell::Family::membrane:mp::cell::Family::volume;
        if(mp::cell::family(in.mode)!=expected)
            throw std::invalid_argument("Study mode '"+in.mode+"' is not available in "+command+".");
        if(!options) throw std::invalid_argument("Expected an options record.");
        for(const auto& [key,value]:*options)
            in.parameters.emplace(key,finite(real(value,span),span));
        in.check=[this,span]{tick(span);};
        in.mesh=mpCellMesh(grid,span);
        const auto out=mp::cell::simulate(in);
        const auto n=in.mesh.points.size();
        const auto& times=out.fields.front().times;
        const auto nf=times.size();
        const auto* mesh=recordFields(grid);
        MpFields common{{"format",std::string("MPSolution-1")},{"mode",in.mode},{"cell_kind",command},{"mesh",grid},
                        {"dimension",I(in.mesh.dimension)},{"converged",I(1)},{"location",std::string("region")},
                        {"points",mpGet(mesh,"vertices")},{"cells",mpGet(mesh,"cells")},{"regions",mpGet(mesh,"regions")},
                        {"times",numericResult(times,nf,1,1,span)},{"time",times.back()}};
        MpFields main,solutions,metrics,traces;
        for(const auto& f:out.fields) {
            const auto w=f.vectors.empty()?std::size_t(1):std::size_t(in.mesh.dimension);
            std::vector<double> samples(n*nf*w),last(n*w);
            for(std::size_t i=0;i<n;++i) {
                if(i%512==0) tick(span);
                for(std::size_t t=0;t<nf;++t) for(std::size_t j=0;j<w;++j)
                    samples[(i*nf+t)*w+j]=w==1?f.values[t][i]:f.vectors[t][i][j];
                std::copy_n(&samples[((i+1)*nf-1)*w],w,&last[i*w]);
            }
            auto r=common;
            r.emplace("field",f.name);
            r.emplace("unit",f.unit);
            r.emplace("width",I(w));
            r.emplace("values",numericResult(last,n,w,1,span));
            if(f.displacement) r.emplace("displacement",r.at("values"));
            r.emplace("samples",nf==1?r.at("values"):numericResult(samples,n,nf*w,1,span));
            if(main.empty()) main=r;
            solutions.emplace(f.name,makeRecord(std::move(r),span));
        }
        for(const auto& [key,value]:out.metrics) metrics.emplace(key,value);
        for(const auto& [key,values]:out.traces) traces.emplace(key,numericResult(values,values.size(),1,1,span));
        main.emplace("solutions",makeRecord(std::move(solutions),span));
        main.emplace("metrics",makeRecord(std::move(metrics),span));
        main.emplace("traces",makeRecord(std::move(traces),span));
        return makeRecord(std::move(main),span);
    }
    Value mpCellView(const std::string& command,const MpFields* r,const MpFields* opts,SourceSpan span) {
        const bool slice=command=="mpslice";
        if(slice) mpKeys(opts,{"field","frame","plane","position","planar","coordinate","show_mesh","deformation_scale"});
        else mpKeys(opts,{"field","frame","coordinate","show_mesh","deformation_scale"});
        const auto check=[this,span]{tick(span);};
        mp::scene::Geometry geometry(mpCellMesh(mpGet(r,"mesh"),span),check);
        if(geometry.mesh().dimension!=3) throw std::invalid_argument("This view requires a tetrahedral cell study.");
        const auto data=cadTable(mpGet(r,"samples"),span);
        const auto n=geometry.mesh().points.size();
        const auto w=mpInteger(r,"width",1,3,span);
        if(data.rows!=n || !data.cols || data.cols%w)
            throw std::invalid_argument("Cell samples must provide one complete row per mesh vertex.");
        const auto frames=I(data.cols/w);
        const auto frame=mpInteger(opts,"frame",frames,frames,span)-1;
        const auto component=mpInteger(opts,"coordinate",1,I(w),span)-1;
        mp::scene::View view;
        if(slice) {
            const auto plane=mpOption(opts,"plane","xy");
            if(plane=="xy") view.cut=2;
            else if(plane=="xz") view.cut=1;
            else if(plane=="yz") view.cut=0;
            else throw std::invalid_argument("Choose plane xy, xz or yz.");
            view.level=finite(real(mpGet(opts,"position"),span),span);
        }
        mp::scene::Field field;
        field.values.emplace_back(n);
        if(extraOption(opts,"deformation_scale")) {
            if(w!=3 || !r->contains("displacement"))
                throw std::invalid_argument("Select the displacement field to show a deformed cell.");
            field.displacement=true;
            field.vectors.emplace_back(n);
            view.deformation=extraReal(opts,"deformation_scale",0,span);
        }
        for(std::size_t i=0;i<n;++i) {
            if(i%512==0) check();
            const auto offset=i*data.cols+frame*w;
            field.values.front()[i]=data.values[offset+component];
            if(field.displacement) std::copy_n(&data.values[offset],3,field.vectors.front()[i].begin());
        }
        const auto surface=geometry.surface(&field,view,check);
        if(surface.empty()) throw std::invalid_argument("No triangles in this view. Check the section position.");
        const bool planar=slice && mpFlag(opts,"planar",false,span);
        mp::FieldView plot;
        for(const auto& triangle:surface) {
            const auto i=std::uint32_t(plot.points.size());
            plot.triangles.push_back({i,i+1,i+2});
            for(const auto& vertex:triangle.nodes) {
                auto p=vertex.point;
                if(planar) {
                    if(view.cut==0) p={p[1],p[2],0};
                    else if(view.cut==1) p={p[0],p[2],0};
                    else p[2]=0;
                }
                plot.points.push_back(p);
                plot.scalars.push_back(vertex.value);
            }
        }
        return mpDrawField(std::move(plot),planar?2:3,mpText(mpGet(r,"field")),mpText(mpGet(r,"unit")),opts,span);
    }
