int callbackSpecial(void* context,const char* name,std::uint32_t kind,const char* hash,
        const double* parameters,std::size_t parameterCount,const double* argument,std::size_t width,
        const double* direction,double* output,double* derivatives,char* error,std::size_t capacity) {
    try {
        if (!name || !argument || !output || width==0 || width>64 ||
            parameterCount>3 || !algebra::special_math::hasFunction(name))
            throw std::runtime_error("Invalid native special-function request.");
        if (callbackCharge(context,64+4*width,error,capacity)!=0) return -1;
        const std::span<const double> fixed(parameters,parameterCount);
        const auto& call=*static_cast<Invocation*>(context);
        std::vector<double> values(width), differential(width);
        if (kind==0 && width==1) {
            values[0]=algebra::special_math::evaluateReal(name,argument[0],fixed);
            if (direction) {
                const auto derivative=algebra::special_math::derivative(name,{argument[0],0},fixed);
                if (derivative.imag()!=0) throw std::domain_error("Native real special-function derivative is not real.");
                differential[0]=derivative.real()*direction[0];
            }
        } else if (kind==1 && width==2) {
            const std::complex<double> z{argument[0],argument[1]};
            const auto value=algebra::special_math::evaluate(name,z,fixed);
            values[0]=value.real(); values[1]=value.imag();
            if (direction) {
                const auto derivative=algebra::special_math::derivative(name,z,fixed)*
                    std::complex<double>{direction[0],direction[1]};
                differential[0]=derivative.real(); differential[1]=derivative.imag();
            }
        } else if (kind==2 && width==5) {
            algebra::Coefficients coefficients{};
            std::copy_n(argument,width,coefficients.begin());
            const algebra::Pentarnion value(algebra::Context(call.gamma),coefficients);
            const auto result=algebra::specialFunction(name,value,fixed);
            std::copy(result.coefficients().begin(),result.coefficients().end(),values.begin());
            if (direction) quadraticSpecialDerivative(name,fixed,argument,direction,width,differential.data());
        } else if (kind==3 && hash && call.specialAlgebras) {
            const auto found=call.specialAlgebras->find(hash);
            if (found==call.specialAlgebras->end() || found->second->dimension()!=width)
                throw std::runtime_error("Native special function lost its immutable algebra definition.");
            const auto& definition=found->second;
            const algebra::universal::Element value(definition,std::vector<double>(argument,argument+width));
            const auto result=algebra::universal::specialFunction(name,value,fixed);
            values=result.coefficients();
            if (direction) {
                const auto& family=definition->builtinKind();
                if (family=="real" || family=="complex" || family=="quaternion" ||
                    family=="octonion" || family=="sedenion")
                    quadraticSpecialDerivative(name,fixed,argument,direction,width,differential.data());
                else throw std::domain_error("Automatic native special-function derivatives require a supported canonical quadratic algebra; evaluate this algebra directly or supply an analytic model derivative.");
            }
        } else throw std::runtime_error("Invalid native special-function argument layout.");
        for (double value:values) if (!std::isfinite(value)) throw std::domain_error("Special-function value is not finite.");
        if (direction) for (double value:differential)
            if (!std::isfinite(value)) throw std::domain_error("Special-function derivative is not finite.");
        std::copy(values.begin(),values.end(),output);
        if (direction) std::copy(differential.begin(),differential.end(),derivatives);
        return 0;
    } catch (const std::domain_error& exception) {
        if (error && capacity) {std::strncpy(error,exception.what(),capacity-1);error[capacity-1]=0;}
        return 1;
    } catch (const std::exception& exception) {
        if (error && capacity) {std::strncpy(error,exception.what(),capacity-1);error[capacity-1]=0;}
        return -1;
    } catch (...) {
        return -1;
    }
}
