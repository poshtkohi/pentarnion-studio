    struct TetraVolumeInput {
        penta_fem_tetra_request_v1 request{};
        std::vector<double> vertices,flux;
        std::vector<uint64_t> cells,faces,essential,natural;

        penta_fem_tetra_request_v1 bind(const penta_fem_volume_request_v1& base) {
            request.base=base;
            request.vertex_count=vertices.size()/3;
            request.element_count=cells.size()/4;
            request.boundary_count=faces.size()/4;
            request.dirichlet_count=essential.size();
            request.neumann_count=natural.size();
            request.vertices=vertices.data();
            request.tetrahedra=cells.data();
            request.boundary_faces=faces.data();
            request.dirichlet_groups=essential.data();
            request.neumann_groups=natural.data();
            request.neumann_flux=flux.data();
            return request;
        }
    };

    TetraVolumeInput tetraVolumeInput(const std::vector<Value>& arguments,const ExtraGeometryFields* fields,SourceSpan span) {
        auto vertices=numericArray(arguments[0],span);
        const auto cells=numericArray(arguments[1],span);
        if(vertices.components!=1||vertices.columns!=3||vertices.rows<4||
           cells.components!=1||cells.columns!=4||cells.rows<1||cells.rows>16384||vertices.rows>4*cells.rows)
            fail("R2215","Tetrahedral FEM needs N-by-3 real vertices and M-by-4 tetrahedra with 1..16384 cells.",span);
        const auto checkedIndex=[&](double value,std::size_t maximum) {
            if(value<1||value>static_cast<double>(maximum)||value!=std::floor(value))
                fail("R2215","Tetrahedral connectivity and group IDs must be bounded positive integers.",span);
            return static_cast<uint64_t>(value);
        };
        constexpr std::size_t maxGroup=2147483647;
        TetraVolumeInput result;
        result.vertices=std::move(vertices.values);
        result.cells.reserve(cells.values.size());
        for(const double value:cells.values)result.cells.push_back(checkedIndex(value,vertices.rows));
        if(const auto* tags=extraOption(fields,"boundary")) {
            const auto array=numericArray(*tags,span);
            if(array.components!=1||array.columns!=4||array.rows>4*cells.rows)
                fail("R2215","Tetrahedral boundary tags must use rows [v1,v2,v3,group].",span);
            result.faces.reserve(array.values.size());
            for(std::size_t i=0;i<array.values.size();++i)
                result.faces.push_back(checkedIndex(array.values[i],i%4==3?maxGroup:vertices.rows));
        }
        if(const auto* groups=extraOption(fields,"dirichlet_groups")) {
            const auto ids=numericVector(*groups,span,false);
            if(ids.size()>4*cells.rows)
                fail("R2215","Too many tetrahedral Dirichlet groups.",span);
            if(ids.size()!=1||ids.front()!=0)
                for(const double id:ids)result.essential.push_back(checkedIndex(id,maxGroup));
        } else result.request.all_dirichlet=1;
        if(const auto* flux=extraOption(fields,"neumann_flux")) {
            const auto array=numericArray(*flux,span);
            if(array.components!=1||array.columns!=2||array.rows>4*cells.rows)
                fail("R2215","Tetrahedral flux data must use rows [group,outward_flux].",span);
            for(std::size_t i=0;i<array.rows;++i) {
                result.natural.push_back(checkedIndex(array.values[2*i],maxGroup));
                result.flux.push_back(array.values[2*i+1]);
            }
        }
        return result;
    }
