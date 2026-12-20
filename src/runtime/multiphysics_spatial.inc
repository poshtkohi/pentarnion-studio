    // Spatial studies reuse the structured solution records. Rebuild the
    // geometry snapshot too, so probes, transfers and restarts use fine nodes.
    mp::SpatialOptions mpSpatialOptions(const MpFields* o,bool solve,mp::Limits& limits,SourceSpan span) {
        mpKeys(o,{"refinement","spatial_adaptive","spatial_rtol","spatial_atol","field_rtol","field_atol",
                  "levels","min_levels","max_refinements","max_elements","max_dofs","max_bytes","max_work",
                  "field","quantity","coordinate","boundary","indicator","indicator_fields","mark_fraction"});
        mp::SpatialOptions a;
        const auto mode=mpOption(o,"refinement",mpFlag(o,"spatial_adaptive",solve,span)?"adaptive":"uniform");
        a.adaptive=mode=="adaptive" || mode=="hp";
        if ((!a.adaptive && mode!="uniform") || a.adaptive!=mpFlag(o,"spatial_adaptive",a.adaptive,span))
            throw std::invalid_argument("Choose uniform, adaptive or hp refinement with consistent spatial_adaptive.");
        if (extraOption(o,"levels") && extraOption(o,"max_refinements"))
            throw std::invalid_argument("Use levels including the original grid or max_refinements excluding it.");
        a.levels=extraOption(o,"levels")?mpInteger(o,"levels",3,12,span):
            1+mpInteger(o,"max_refinements",2,11,span);
        a.minLevels=mpInteger(o,"min_levels",2,12,span);
        limits.maxCells=mpInteger(o,"max_elements",I(limits.maxCells),I(limits.maxCells),span);
        limits.maxDofs=mpInteger(o,"max_dofs",I(limits.maxDofs),I(limits.maxDofs),span);
        limits.maxBytes=mpInteger(o,"max_bytes",I(limits.maxBytes),I(limits.maxBytes),span);
        a.maxWork=mpInteger(o,"max_work",1000000,1200000,span);
        a.rtol=extraReal(o,"spatial_rtol",a.rtol,span);
        a.atol=extraReal(o,"spatial_atol",a.atol,span);
        a.fieldRtol=extraReal(o,"field_rtol",a.rtol,span);
        a.fieldAtol=extraReal(o,"field_atol",a.fieldAtol,span);
        a.markFraction=extraReal(o,"mark_fraction",a.markFraction,span);
        a.field=mpOption(o,"field");
        a.quantity=mpOption(o,"quantity","maximum");
        a.indicator=mpOption(o,"indicator","combined");
        a.boundary=mpOption(o,"boundary");
        a.coordinate=mpInteger(o,"coordinate",1,16,span)-1;
        if (extraOption(o,"indicator_fields"))
            a.indicatorFields=mpFieldList(mpOption(o,"indicator_fields"));
        return a;
    }

    Value mpSpatialMesh(const mp::Mesh& mesh,SourceSpan span) {
        cad::Mesh grid;
        const auto d=static_cast<std::size_t>(mesh.dimension);
        const auto n=mesh.cells.size();
        grid.vertices={mesh.vertices.size(),d,{}};
        for (const auto& p:mesh.vertices)
            for (std::size_t j=0;j<d;++j) grid.vertices.values.push_back(p[j]);
        grid.cells={n,d+1,{}};
        grid.regions={n,1,{}};
        grid.quality={n,1,{}};
        std::size_t row=0;
        for (const auto& cell:mesh.cells) {
            if (!(row++%1024)) tick(span);
            grid.regions.values.push_back(cell.tag);
            for (std::size_t k=0;k<=d;++k) grid.cells.values.push_back(double(cell.nodes[k]+1));
            // Use the same scale-independent simplex mean ratio as cadmesh.
            long double sum=0;
            std::array<std::array<long double,3>,3> edge{};
            for (std::size_t j=1;j<=d;++j) for (std::size_t k=0;k<j;++k)
                for (std::size_t l=0;l<d;++l) {
                    const long double delta=static_cast<long double>(mesh.vertices.at(cell.nodes[j])[l])-
                                            mesh.vertices.at(cell.nodes[k])[l];
                    if (!k) edge[j-1][l]=delta;
                    sum+=delta*delta;
                }
            const auto& [u,v,w]=edge;
            auto det=u[0]*v[1]-u[1]*v[0];
            if (d==3) det=det*w[2]+(u[1]*v[2]-u[2]*v[1])*w[0]+(u[2]*v[0]-u[0]*v[2])*w[1];
            const auto jac=std::abs(det);
            const auto q=(d==2?2*std::sqrt(3.L)*jac:12*std::pow(jac/2,2.L/3))/sum;
            grid.quality.values.push_back(double(std::min(1.L,q)));
            grid.measure+=double(jac/(d==2?2:6));
        }
        auto facets=[&](const auto& rows,cad::Table& tab){
            tab={rows.size(),d+1,{}};
            for (const auto& f:rows) {
                for (std::size_t j=0;j<d;++j) tab.values.push_back(double(f.nodes[j]+1));
                tab.values.push_back(f.tag);
            }
        };
        facets(mesh.boundary,grid.boundary);
        facets(mesh.interfaces,grid.interfaces);
        if (!mesh.midpoints.empty()) {
            grid.midpoints={mesh.midpoints.size(),d+2,{}};
            for (const auto& [edge,x]:mesh.midpoints) {
                grid.midpoints.values.push_back(double(edge[0]+1));
                grid.midpoints.values.push_back(double(edge[1]+1));
                grid.midpoints.values.insert(grid.midpoints.values.end(),x.begin(),x.begin()+d);
            }
        }
        cad::validate(grid);
        if (grid.midpoints.rows) grid.measure=cad::curvedMeasure(grid,[this,span]{tick(span);});
        return cadMeshValue(grid,span);
    }

    Value mpFineModel(const Value& original,const mp::Component& c,const Value& mesh,SourceSpan span) {
        auto m=*mpRecord(original,"MPModel-1");
        auto steps=*recordFields(mpGet(&m,"steps"));
        bool active=false;
        for (std::size_t i=1;i<=steps.size();++i) {
            auto& item=steps.at("step"+std::to_string(i));
            auto step=*recordFields(item);
            const auto cmd=mpText(mpGet(&step,"command"));
            const auto key=mpText(mpGet(&step,"arg1"));
            if (cmd=="mpcomponent") {
                active=key==c.name;
                if (active) step["arg2"]=mesh;
            } else if (active && cmd=="mpfield") {
                for (const auto& f:c.fields) if (f.name==key && f.width==1 && f.initial.size()>1) {
                    auto options=*recordFields(mpGet(&step,"options"));
                    options["initial"]=numericResult(f.initial,f.initial.size(),1,1,span);
                    step["options"]=makeRecord(std::move(options),span);
                }
            } else if (active && cmd=="mpselect") {
                for (const auto& s:c.selections) if (s.name==key && !s.inherited.empty()) {
                    std::vector<double> rows;
                    for (auto j:s.inherited) rows.push_back(double(j+1));
                    step["refined_rows"]=numericResult(rows,rows.size(),1,1,span);
                }
            } else continue;
            item=makeRecord(std::move(step),span);
        }
        m["steps"]=makeRecord(std::move(steps),span);
        return makeRecord(std::move(m),span);
    }

    void mpSpatialReport(MpFields& r,const mp::SpatialResult& result,SourceSpan span) {
        const auto n=result.history.size();
        std::vector<double> history,absolute,relative,valid;
        for (const auto& h:result.history) {
            history.insert(history.end(),{double(valid.size()+1),double(h.cells),double(h.dofs),h.quantity,
                h.absolute,h.relative,h.fieldChange,h.rate,double(h.marked)});
            absolute.insert(absolute.end(),h.rms.begin(),h.rms.end());
            relative.insert(relative.end(),h.relativeRms.begin(),h.relativeRms.end());
            valid.push_back(h.rateValid?1.:0.);
        }
        r["spatial_history"]=numericResult(history,n,9,1,span);
        r["field_rms"]=numericResult(absolute,n,absolute.size()/n,1,span);
        r["field_changes"]=numericResult(relative,n,relative.size()/n,1,span);
        r["spatial_levels"]=I(n);
        r["spatial_converged"]=I(result.converged);
        r["spatial_status"]=result.status;
        r["spatial_quantity"]=result.quantity;
        r["spatial_field"]=result.field;
        auto column=[&](const char* key,const std::vector<double>& v){
            r[key]=numericResult(v,v.size(),1,1,span);
        };
        column("rate_valid",valid);
        column("indicators",result.indicators);
        column("jump_indicators",result.jump);
        column("residual_indicators",result.residual);
        column("recovery_indicators",result.recovery);
        column("marking_scores",result.scores);
    }

    void mpSpatialPlot(const Value& value,const MpFields* o,SourceSpan span) {
        mpKeys(o,{"quantity","field"});
        auto* r=mpRecord(value,"MPSolution-1");
        if (!extraOption(r,"spatial_history"))
            throw std::invalid_argument("Run a spatial study first.");
        const auto field=mpText(mpGet(r,"spatial_field"));
        if (mpOption(o,"field",field)!=field)
            throw std::invalid_argument("Use the monitored spatial field '"+field+"'.");
        if (mpOption(o,"quantity")=="convergence") {
            const auto a=cadTable(mpGet(r,"spatial_history"),span);
            if (a.cols!=9 || !a.rows) throw std::invalid_argument("Missing mesh convergence data.");
            reservePlotPoints(a.rows,span);
            auto action=figureAction(FigureActionKind::Plot,span);
            action.dimensions=2;
            action.axes={-1,-1,-1};
            PlotCurve curve;
            curve.label=mpText(mpGet(r,"spatial_quantity"))+" ("+field+")";
            for (std::size_t i=0;i<a.rows;++i) curve.points.push_back({a.values[i*9+1],a.values[i*9+3],0.});
            action.curves.push_back(std::move(curve));
            result_.figureActions.push_back(std::move(action));
            return;
        }
        const auto v=mpResult(value,field,span);
        auto part=*mpRecord(v,"MPSolution-1");
        const auto cells=cadTable(mpGet(&part,"cells"),span);
        const auto elements=cadTable(mpGet(r,"indicators"),span);
        if (cells.rows!=elements.values.size()) throw std::invalid_argument("Invalid indicator layout.");
        auto rows=cadTable(mpGet(&part,"points"),span).rows;
        std::vector<double> sums(rows),counts(rows);
        for (std::size_t i=0;i<cells.rows;++i) {
            if (i%1024==0) tick(span);
            for (std::size_t j=0;j<cells.cols;++j) {
                const auto a=cells.values[i*cells.cols+j];
                if (!(a>=1 && a<=double(rows) && std::floor(a)==a))
                    throw std::invalid_argument("Invalid indicator connectivity.");
                sums[std::size_t(a)-1]+=elements.values[i];
                counts[std::size_t(a)-1]+=1;
            }
        }
        if (extraOption(&part,"element_orders")) {
            auto space=mpReportSpace(&part,span);
            for (std::size_t i=0;i<cells.rows;++i) {
                const auto& e=space.elements.at(i);
                for (int j=space.domain.corners;j<e.count;++j) {
                    sums.at(e.nodes[j])+=elements.values[i];
                    counts.at(e.nodes[j])+=1;
                }
            }
        }
        for (std::size_t i=0;i<rows;++i) sums[i]/=std::max(counts[i],1.);
        part["values"]=numericResult(sums,rows,1,1,span);
        part["width"]=I(1);
        part["unit"]=std::string("indicator");
        const MpFields empty;
        mpDisplay(&part,&empty,span);
    }
