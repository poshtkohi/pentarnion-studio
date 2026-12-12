    Value linalgPod(const std::vector<Value>& args, SourceSpan span) {
        auto input=linalgInput(args.at(0),span);
        const auto rows=static_cast<std::size_t>(input.view.rows);
        const auto snapshots=static_cast<std::size_t>(input.view.columns);
        const auto available=std::min(rows,snapshots);
        if(input.view.width!=1||rows==0||snapshots==0||rows>512||snapshots>512||
           rows*snapshots>100000)
            fail("R1961","POD accepts a nonempty real snapshot matrix with up to 512 rows and columns and 100000 values.",span);
        const auto count=integer(args.at(1),span);
        if(count<0||static_cast<std::size_t>(count)>available)
            fail("R1961","POD rank must be between 0 and the smaller snapshot matrix dimension.",span);
        const auto rank=static_cast<std::size_t>(count);
        bool center=true;
        if(args.size()==3) {
            const auto* record=std::get_if<RecordValue>(&args.back());
            if(!record)fail("R1961","POD settings require an options record.",span);
            for(const auto& [key,value]:(*record)->fields) {
                if(key!="center")fail("R1961","Unknown POD option: "+key,span);
                const auto flag=integer(value,span);
                if(flag!=0&&flag!=1)fail("R1961","POD center must be 0 or 1.",span);
                center=flag!=0;
            }
        }

        linalgCharge(8.0L*rows*snapshots*available+2.0L*rows*snapshots*rank+
                     static_cast<long double>(rows)*rank*rank,span);
        double scale=0;
        for(const double value:input.data) {
            tick(span);
            scale=std::max(scale,std::abs(finite(value,span)));
        }
        if(scale==0)scale=1;
        std::vector<double> normalized(input.data.size());
        std::vector<long double> meanNormalized(rows);
        long double inputNorm=0;
        for(std::size_t row=0;row<rows;++row) {
            tick(span);
            const auto offset=row*snapshots;
            const long double reference=center?input.data[offset]:0;
            const auto scaledDifference=[&](double value) {
                const auto difference=static_cast<long double>(value)-reference;
                return std::isfinite(difference)?difference/scale:static_cast<long double>(value)/scale-reference/scale;
            };
            long double rowOffset=0;
            if(center)
                for(std::size_t col=0;col<snapshots;++col)
                    rowOffset+=scaledDifference(input.data[offset+col]);
            rowOffset/=snapshots;
            meanNormalized[row]=reference/scale+rowOffset;
            for(std::size_t col=0;col<snapshots;++col) {
                auto& value=normalized[offset+col];
                value=static_cast<double>(scaledDifference(input.data[offset+col])-rowOffset);
                inputNorm=std::hypot(inputNorm,static_cast<long double>(value));
            }
        }

        auto options=linalgOptions(nullptr,span);
        options.settings.threads=1;
        LinalgOutput svd;
        linalgOutput(svd,0,rows,available,span);
        linalgOutput(svd,1,available,available,span);
        linalgOutput(svd,2,snapshots,available,span);
        linalgOutput(svd,3,available,1,span);
        auto request=linalgRequest(PENTA_LA_SVD,options);
        request.a={rows,snapshots,normalized.size(),1,0,normalized.data()};
        linalgCompute(request,svd,options,span);
        tick(span);

        const auto& singular=svd.data[3];
        long double retainedNorm=0,predictedError=0;
        for(std::size_t mode=0;mode<available;++mode) {
            if(singular[mode]<0||(mode&&singular[mode]>singular[mode-1]))
                fail("R1962","POD received invalid singular values.",span);
            const auto value=static_cast<long double>(singular[mode]);
            if(mode<rank)retainedNorm=std::hypot(retainedNorm,value);
            else predictedError=std::hypot(predictedError,value);
        }

        // Make the sign of each retained direction reproducible. A repeated
        // singular value may still leave the basis or the cutoff subspace nonunique.
        std::vector<double> basis(rows*rank), coordinates(rank*snapshots);
        for(std::size_t mode=0;mode<rank;++mode) {
            std::size_t pivot=0;
            for(std::size_t row=1;row<rows;++row)
                if(std::abs(svd.data[0][row*available+mode])>
                   std::abs(svd.data[0][pivot*available+mode]))pivot=row;
            const double sign=svd.data[0][pivot*available+mode]<0?-1:1;
            for(std::size_t row=0;row<rows;++row)
                basis[row*rank+mode]=sign*svd.data[0][row*available+mode];
            for(std::size_t col=0;col<snapshots;++col) {
                tick(span);
                long double coefficient=0;
                for(std::size_t row=0;row<rows;++row)
                    coefficient+=static_cast<long double>(basis[row*rank+mode])*normalized[row*snapshots+col];
                coordinates[mode*snapshots+col]=static_cast<double>(coefficient);
            }
        }

        // Independently project and reconstruct the original scaled, centered
        // snapshots. The measured error does not use the right SVD factors.
        const auto restore=[&](long double value) {
            return finite(static_cast<double>(value*scale),span);
        };
        std::vector<double> reconstruction(input.data.size());
        long double observedError=0,returnedError=0;
        for(std::size_t row=0;row<rows;++row) {
            for(std::size_t col=0;col<snapshots;++col) {
                tick(span);
                long double reconstructed=0;
                for(std::size_t mode=0;mode<rank;++mode)
                    reconstructed+=static_cast<long double>(basis[row*rank+mode])*coordinates[mode*snapshots+col];
                const auto index=row*snapshots+col;
                const auto residual=static_cast<long double>(normalized[index])-reconstructed;
                observedError=std::hypot(observedError,residual);
                reconstruction[index]=restore(reconstructed+meanNormalized[row]);
                const auto rawDifference=static_cast<long double>(input.data[index])-reconstruction[index];
                const auto returnedResidual=std::isfinite(rawDifference)?rawDifference/scale:
                    static_cast<long double>(input.data[index])/scale-reconstruction[index]/scale;
                returnedError=std::hypot(returnedError,returnedResidual);
            }
        }

        long double orthogonality=0;
        for(std::size_t i=0;i<rank;++i) {
            for(std::size_t j=0;j<rank;++j) {
                tick(span);
                long double error=i==j?-1:0;
                for(std::size_t row=0;row<rows;++row)
                    error+=static_cast<long double>(basis[row*rank+i])*basis[row*rank+j];
                orthogonality=std::hypot(orthogonality,error);
            }
        }
        const auto checkTolerance=256.0L*std::numeric_limits<double>::epsilon()*std::max(rows,snapshots);
        const auto singularNorm=std::hypot(retainedNorm,predictedError);
        const auto retainedRatio=singularNorm==0?1.0L:retainedNorm/singularNorm;
        if(orthogonality>checkTolerance||
           std::abs(observedError-predictedError)>checkTolerance*inputNorm||
           std::abs(singularNorm-inputNorm)>checkTolerance*inputNorm)
            fail("R1962","POD failed its independent projection error or orthogonality check.",span);

        std::vector<double> fullSingular(available);
        for(std::size_t mode=0;mode<available;++mode)fullSingular[mode]=restore(singular[mode]);
        for(auto& coordinate:coordinates)coordinate=restore(coordinate);
        std::vector<double> mean(rows);
        for(std::size_t row=0;row<rows;++row)mean[row]=restore(meanNormalized[row]);

        const auto gapTolerance=std::numeric_limits<double>::epsilon()*
            static_cast<double>(std::max(rows,snapshots))*singular.front();
        const bool degenerateCut=rank>0&&rank<available&&singular[rank-1]-singular[rank]<=gapTolerance;

        return makeRecord({
            {"basis",numericResult(basis,rows,rank,1,span)},
            {"coordinates",numericResult(coordinates,rank,snapshots,1,span)},
            {"reconstruction",numericResult(reconstruction,rows,snapshots,1,span)},
            {"mean",numericResult(mean,rows,1,1,span)},
            {"singular_values",numericResult(fullSingular,available,1,1,span)},
            {"rank",I(rank)},{"numerical_rank",I(svd.result.rank)},{"centered",I(center)},
            {"degenerate_cut",I(degenerateCut)},{"backend_threads",I(svd.result.backend_threads)},
            {"retained_energy_fraction",static_cast<double>(retainedRatio*retainedRatio)},
            {"discarded_frobenius",restore(predictedError)},
            {"projection_error",restore(observedError)},
            {"reconstruction_error",restore(returnedError)},
            {"relative_error",inputNorm==0?0.0:finite(static_cast<double>(returnedError/inputNorm),span)},
            {"orthogonality_error",static_cast<double>(orthogonality)},
            {"verification",std::string("numerical_residual_checked")}
        },span);
    }
