namespace surface_geometry {
using Scalar=RationalFunction;
using Vector=std::array<Scalar,3>;

Json compute(Ring& ring,const Json& request) {
    requireRationalFunctionParameters(ring);
    const auto& entries=request.at("entries");
    if(ring.ids.size()!=2||!entries.is_array()||entries.size()!=3)
        throw Error(1,"An exact surface requires three rational coordinates in two declared parameters.");
    ParameterField field{ring};
    Vector embedding,du,dv,duu,duv,dvv;
    for(std::size_t i=0;i<3;++i) {
        embedding[i]=poisson_structure::read(field,entries[i]);
        du[i]=metric_geometry::derivative(field,embedding[i],0);
        dv[i]=metric_geometry::derivative(field,embedding[i],1);
        duu[i]=metric_geometry::derivative(field,du[i],0);
        duv[i]=metric_geometry::derivative(field,du[i],1);
        dvv[i]=metric_geometry::derivative(field,dv[i],1);
        metric_geometry::verify(duv[i]==metric_geometry::derivative(field,dv[i],0),
            "The exact surface mixed derivatives disagree.");
    }
    checkRationalFunctionExclusions(ring);
    const auto dot=[&](const Vector& a,const Vector& b) {
        Scalar sum;
        for(std::size_t i=0;i<3;++i)sum=field.add(sum,field.multiply(a[i],b[i]));
        return sum;
    };
    Vector normal;
    for(std::size_t i=0;i<3;++i) {
        const auto j=(i+1)%3,k=(i+2)%3;
        normal[i]=metric_geometry::difference(field,field.multiply(du[j],dv[k]),field.multiply(du[k],dv[j]));
    }
    const auto e=dot(du,du),f=dot(du,dv),g=dot(dv,dv);
    const auto determinant=metric_geometry::difference(field,field.multiply(e,g),field.multiply(f,f));
    metric_geometry::verify(dot(normal,normal)==determinant&&dot(normal,du)==Scalar{}&&dot(normal,dv)==Scalar{},
        "The exact normal did not verify the Gram determinant and orthogonality identities.");
    auto result=status("exact_surface_geometry_verified","regular_rational_surface_chart");
    auto conditions=[&] {
        auto guards=Json::array();
        for(const auto& item:ring.context.conditions())
            guards.push_back({{"relation",item.relation},{"expression",ring.context.source(item.expression)}});
        return guards;
    };
    // Form and check all rational outputs before recording their shared domain.
    if(determinant==Scalar{}) {
        result["surface_status"]="everywhere_singular";
        result["determinant"]="0";
        result["conditions"]=conditions();
        result["text"]="The surface Jacobian has rank below two throughout its domain.";
        return result;
    }
    const auto l=dot(duu,normal),m=dot(duv,normal),n=dot(dvv,normal);
    const auto inverseDet=field.reciprocal(determinant);
    const auto inverseDetSquared=field.multiply(inverseDet,inverseDet);
    const auto weightedSecondDet=metric_geometry::difference(field,field.multiply(l,n),field.multiply(m,m));
    const auto gaussian=field.multiply(weightedSecondDet,inverseDetSquared);
    const auto twoF=field.add(f,f);
    const auto weightedTrace=metric_geometry::difference(field,field.add(field.multiply(e,n),field.multiply(g,l)),
                                                         field.multiply(twoF,m));
    const Scalar half{Rational(1)/2,{}};
    const auto halfTrace=field.multiply(half,weightedTrace);
    const auto normalWeight=field.multiply(halfTrace,inverseDetSquared);
    Vector mean;
    for(std::size_t i=0;i<3;++i)mean[i]=field.multiply(normalWeight,normal[i]);
    const auto expectedMeanSquared=field.multiply(field.multiply(halfTrace,halfTrace),
                                                  field.multiply(inverseDetSquared,inverseDet));
    metric_geometry::verify(dot(mean,mean)==expectedMeanSquared&&dot(mean,du)==Scalar{}&&dot(mean,dv)==Scalar{},
        "The exact mean curvature vector failed its normal-space identities.");

    const std::array<Scalar,4> first{e,f,f,g},second{l,m,m,n};
    const std::array<Scalar,6> tangent{du[0],dv[0],du[1],dv[1],du[2],dv[2]};
    result.update(poisson_structure::matrixJson(field,2,2,first));
    result["matrices"]={{"weighted_second_form",poisson_structure::matrixJson(field,2,2,second)},
        {"tangent",poisson_structure::matrixJson(field,3,2,tangent)},
        {"normal",poisson_structure::matrixJson(field,3,1,normal)},
        {"mean_curvature_vector",poisson_structure::matrixJson(field,3,1,mean)}};
    result["surface_status"]="verified_on_regular_domain";
    result["determinant"]=field.source(determinant);
    result["gaussian_curvature"]=field.source(gaussian);
    result["mean_curvature_squared"]=field.source(expectedMeanSquared);
    result["evidence"]="exact_identity_checked";
    result["conditions"]=conditions();
    return result;
}
} // namespace surface_geometry