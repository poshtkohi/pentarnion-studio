    Value linalgBalancedTruncation(const std::vector<Value>& args,SourceSpan span) {
        if(args.size()!=4)fail("R1961","Use balanced_truncation(A,B,C,rank) for a continuous-time real LTI system.",span);
        const auto a=linalgInput(args[0],span);
        const auto b=linalgInput(args[1],span);
        const auto c=linalgInput(args[2],span);
        const auto n=static_cast<std::size_t>(a.view.rows);
        const auto inputs=static_cast<std::size_t>(b.view.columns);
        const auto outputs=static_cast<std::size_t>(c.view.rows);
        const auto requested=integer(args[3],span);
        if(a.view.width!=1||b.view.width!=1||c.view.width!=1||n<1||n>8||
           a.view.columns!=n||b.view.rows!=n||c.view.columns!=n||
           inputs<1||inputs>16||outputs<1||outputs>16||requested<1||requested>static_cast<I>(n))
            fail("R1961","Balanced truncation needs real compatible A/B/C, order 1..8, 1..16 inputs and outputs, and a valid retained rank.",span);
        const auto r=static_cast<std::size_t>(requested);
        const auto nn=n*n;
        linalgCharge(16.0L*nn*nn*nn,span);
        auto options=linalgOptions(nullptr,span);
        options.settings.threads=1;
        const auto requestMatrix=[](const std::vector<double>& data,std::size_t rows,std::size_t columns) {
            return penta_linalg_matrix_v1{rows,columns,data.size(),1,0,data.data()};
        };
        const auto transposed=[](const std::vector<double>& data,std::size_t rows,std::size_t columns) {
            std::vector<double> result(data.size());
            for(std::size_t i=0;i<rows;++i)for(std::size_t j=0;j<columns;++j)
                result[j*rows+i]=data[i*columns+j];
            return result;
        };
        const auto product=[&](const std::vector<double>& x,const std::vector<double>& y,
                               std::size_t rows,std::size_t inner,std::size_t columns) {
            std::vector<double> result(rows*columns);
            for(std::size_t i=0;i<rows;++i)for(std::size_t j=0;j<columns;++j) {
                long double sum=0;
                for(std::size_t k=0;k<inner;++k)
                    sum+=static_cast<long double>(x[i*inner+k])*y[k*columns+j];
                result[i*columns+j]=finite(static_cast<double>(sum),span);
            }
            return result;
        };
        const auto norm=[](const std::vector<double>& data) {
            long double result=0;
            for(const auto v:data)result=std::hypot(result,static_cast<long double>(v));
            return result;
        };
        const auto stability=[&](const std::vector<double>& data,std::size_t order) {
            LinalgOutput spectrum;
            for(std::size_t k=0;k<4;++k)linalgOutput(spectrum,k,order,k<2?order:1,span);
            auto request=linalgRequest(PENTA_LA_EIGEN,options);
            request.a=requestMatrix(data,order,order);
            linalgCompute(request,spectrum,options,span);
            const auto abscissa=*std::max_element(spectrum.data[2].begin(),spectrum.data[2].end());
            const auto margin=128*std::numeric_limits<double>::epsilon()*norm(data);
            if(!std::isfinite(abscissa)||!std::isfinite(margin)||abscissa>=-margin)
                fail("R1962","Balanced truncation requires resolved continuous-time stability in both models.",span);
            return abscissa;
        };
        const auto fullAbscissa=stability(a.data,n);
        const auto gramian=[&](const std::vector<double>& generator,const std::vector<double>& forcing) {
            // Vectorize A X + X A^T using the row-major element order.
            std::vector<double> equations(nn*nn),rhs(nn);
            for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j) {
                const auto row=i*n+j;
                rhs[row]=-forcing[row];
                for(std::size_t k=0;k<n;++k) {
                    equations[row*nn+k*n+j]+=generator[i*n+k];
                    equations[row*nn+i*n+k]+=generator[j*n+k];
                }
            }
            LinalgOutput solve;
            linalgOutput(solve,0,nn,1,span);
            auto request=linalgRequest(PENTA_LA_SOLVE,options);
            request.a=requestMatrix(equations,nn,nn);
            request.b=requestMatrix(rhs,nn,1);
            linalgCompute(request,solve,options,span);
            if(!solve.result.converged)
                fail("R1962","A Lyapunov equation failed its numerical solve checks.",span);
            auto& value=solve.data[0];
            for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<i;++j)
                value[i*n+j]=value[j*n+i]=std::midpoint(value[i*n+j],value[j*n+i]);
            const auto left=product(generator,value,n,n,n);
            const auto right=transposed(left,n,n);
            std::vector<double> residual(nn);
            for(std::size_t i=0;i<nn;++i)
                residual[i]=finite(static_cast<double>(static_cast<long double>(left[i])+right[i]+forcing[i]),span);
            const auto scale=2*norm(generator)*norm(value)+norm(forcing);
            const double error=scale>0?static_cast<double>(norm(residual)/scale):0.0;
            if(!std::isfinite(error)||error>1e-11)
                fail("R1962","The symmetrized Gramian failed its independent Lyapunov residual check.",span);

            LinalgOutput cholesky;
            linalgOutput(cholesky,0,n,n,span);
            request=linalgRequest(PENTA_LA_CHOLESKY_FACTOR,options);
            request.a=requestMatrix(value,n,n);
            linalgCompute(request,cholesky,options,span);
            return std::pair{std::move(cholesky.data[0]),error};
        };
        const auto controllability=gramian(a.data,product(b.data,transposed(b.data,n,inputs),n,inputs,n));
        const auto cTranspose=transposed(c.data,outputs,n);
        const auto observability=gramian(transposed(a.data,n,n),product(cTranspose,c.data,n,outputs,n));
        const auto lqT=transposed(observability.first,n,n);
        const auto margins=product(lqT,controllability.first,n,n,n);
        LinalgOutput svd;
        for(std::size_t k=0;k<4;++k)linalgOutput(svd,k,n,k<3?n:1,span);
        auto request=linalgRequest(PENTA_LA_SVD,options);
        request.a=requestMatrix(margins,n,n);
        linalgCompute(request,svd,options,span);
        const auto& sigma=svd.data[3];
        const auto rankMargin=128*std::numeric_limits<double>::epsilon()*static_cast<double>(n)*sigma.front();
        if(sigma.back()<=rankMargin||svd.result.rank<n)
            fail("R1962","The numerical realization is not demonstrably minimal.",span);
        if(r<n&&sigma[r-1]-sigma[r]<=rankMargin)
            fail("R1962","The retained rank splits an unresolved Hankel singular-value cluster.",span);
        std::vector<double> v(n*r),ut(r*n);
        long double tail=0;
        for(std::size_t j=0;j<n;++j) {
            if(j>=r){tail+=sigma[j];continue;}
            const double root=std::sqrt(sigma[j]);
            for(std::size_t i=0;i<n;++i) {
                v[i*r+j]=finite(svd.data[2][i*n+j]/root,span);
                ut[j*n+i]=finite(svd.data[0][i*n+j]/root,span);
            }
        }
        const auto lift=product(controllability.first,v,n,n,r);
        const auto project=product(ut,lqT,r,n,n);
        auto identityError=product(project,lift,r,n,r);
        for(std::size_t i=0;i<r;++i)identityError[i*r+i]-=1;
        const auto defect=norm(identityError);
        if(defect>1e-9L)
            fail("R1962","The computed projection and lift failed the biorthogonality check.",span);
        const auto reducedA=product(project,product(a.data,lift,n,n,r),r,n,r);
        const auto reducedB=product(project,b.data,r,n,inputs);
        const auto reducedC=product(c.data,lift,outputs,n,r);
        const auto reducedAbscissa=stability(reducedA,r);
        return makeRecord({
            {"A",numericResult(reducedA,r,r,1,span)},{"B",numericResult(reducedB,r,inputs,1,span)},
            {"C",numericResult(reducedC,outputs,r,1,span)},{"lift",numericResult(lift,n,r,1,span)},
            {"project",numericResult(project,r,n,1,span)},{"hankel_values",numericResult(sigma,n,1,1,span)},
            {"rank",requested},{"error_bound_estimate",finite(static_cast<double>(2*tail),span)},
            {"biorthogonality_error",static_cast<double>(defect)},{"controllability_residual",controllability.second},
            {"observability_residual",observability.second},{"full_spectral_abscissa",fullAbscissa},
            {"reduced_spectral_abscissa",reducedAbscissa},{"verification",std::string("numerical_residual_checked")}
        },span);
    }
