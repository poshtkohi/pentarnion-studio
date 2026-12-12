namespace curve_geometry {
using Scalar=RationalFunction;
using Vector=std::array<Scalar,3>;

Json compute(Ring& ring,const Json& request) {
    requireRationalFunctionParameters(ring);
    const auto& entries=request.at("entries");
    if(ring.ids.size()!=1||!entries.is_array()||entries.size()!=3)
        throw Error(1,"Exact curve geometry requires three rational coordinates and one declared parameter.");
    ParameterField field{ring};
    Vector velocity,acceleration;
    for(std::size_t i=0;i<velocity.size();++i) {
        const auto coordinate=poisson_structure::read(field,entries[i]);
        velocity[i]=metric_geometry::derivative(field,coordinate,0);
        acceleration[i]=metric_geometry::derivative(field,velocity[i],0);
    }
    checkRationalFunctionExclusions(ring);
    const auto dot=[&](const Vector& a,const Vector& b) {
        Scalar sum;
        for(std::size_t i=0;i<a.size();++i)sum=field.add(sum,field.multiply(a[i],b[i]));
        return sum;
    };
    const auto speedSquared=dot(velocity,velocity);
    auto result=status("exact_curve_geometry_verified","regular_rational_space_curve");
    const auto conditions=[&] {
        auto guards=Json::array();
        for(const auto& item:ring.context.conditions())
            guards.push_back({{"relation",item.relation},{"expression",ring.context.source(item.expression)}});
        return guards;
    };
    if(speedSquared==Scalar{}) {
        result["curve_status"]="everywhere_singular";
        result["speed_squared"]="0";
        result["conditions"]=conditions();
        result["text"]="The curve has zero velocity throughout its domain.";
        return result;
    }
    const auto tangential=dot(velocity,acceleration);
    const auto speedSquaredInverse=field.reciprocal(speedSquared);
    const auto scale=field.multiply(tangential,speedSquaredInverse);
    Vector curvature;
    for(std::size_t i=0;i<curvature.size();++i)
        curvature[i]=field.multiply(speedSquaredInverse,metric_geometry::difference(field,
            acceleration[i],field.multiply(scale,velocity[i])));

    const auto speedFourthInverse=field.multiply(speedSquaredInverse,speedSquaredInverse);
    const auto speedSixthInverse=field.multiply(speedFourthInverse,speedSquaredInverse);
    const auto gram=metric_geometry::difference(field,field.multiply(speedSquared,dot(acceleration,acceleration)),
        field.multiply(tangential,tangential));
    const auto squaredCurvature=field.multiply(gram,speedSixthInverse);
    metric_geometry::verify(dot(velocity,curvature)==Scalar{}&&dot(curvature,curvature)==squaredCurvature&&
        metric_geometry::derivative(field,speedSquared,0)==field.add(tangential,tangential),
        "Exact curve geometry failed the speed, orthogonality or curvature norm identity.");

    result.update(poisson_structure::matrixJson(field,3,1,velocity));
    result["matrices"]={{"acceleration",poisson_structure::matrixJson(field,3,1,acceleration)},
        {"curvature_vector",poisson_structure::matrixJson(field,3,1,curvature)}};
    result["curve_status"]="verified_on_regular_domain";
    result["speed_squared"]=field.source(speedSquared);
    result["curvature_squared"]=field.source(squaredCurvature);
    result["evidence"]="exact_identity_checked";
    result["conditions"]=conditions();
    return result;
}
} // namespace curve_geometry