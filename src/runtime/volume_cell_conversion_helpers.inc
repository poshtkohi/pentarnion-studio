    std::optional<Value> volumeCellConversionCall(const Expr& expression,const std::vector<Value>& arguments) {
        if(expression.text!="tetrahedralize_volume")return {};
        const auto span=expression.span;
        requireOutsideIterationObserver(span);
        if(arguments.size()!=2)fail("R2215","Use tetrahedralize_volume(vertices,cells).",span);
        const auto vertices=numericArray(arguments[0],span);
        const auto cells=numericArray(arguments[1],span);
        if(vertices.components!=1||vertices.logical||vertices.columns!=3||
           cells.components!=1||cells.logical||!cells.rows||
           (cells.columns!=5&&cells.columns!=6&&cells.columns!=8))
            fail("R2215","Supply Nx3 real vertices and homogeneous pyramid, prism or hexahedron connectivity.",span);
        if(cells.rows>options_.maxMatrixElements/24||cells.rows>options_.maxMatrixCoordinates/24)
            fail("R1902","The tetrahedralized mesh exceeds the output allocation limit.",span);
        try {
            std::size_t work=0;
            const auto result=fem::tetrahedralizeCells(vertices.values,cells.values,cells.columns,[&](std::size_t count) {
                if(count>options_.maxNativeOperations-work)
                    fail("R1005","Tetrahedralization exceeded the native work allowance.",span);
                work+=count;
                chargeNumericWork(count,span);
            });
            return makeRecord({{"vertices",arguments[0]},
                {"tetrahedra",numericResult(result.tetrahedra,result.parent.size(),4,1,span)},
                {"parent_cells",numericResult(result.parent,result.parent.size(),1,1,span)},
                {"cell_volume",numericResult(result.cellVolume,result.cellVolume.size(),1,1,span)},
                {"native_operations",I(result.work)}},span);
        } catch(const fem::VolumeCellError& error) {
            fail("R2215",error.what(),span);
        }
    }
