// Exact local planar Hopf certificate in physical time.
namespace planar_hopf {

using Point=std::array<Rational,3>;

Rational evaluate(Ring& ring,const Polynomial& polynomial,const Point& point) {
    Rational value=0;
    for(const auto& [powers,coefficient]:polynomial) {
        auto term=coefficient;
        for(std::size_t axis=0;axis<point.size();++axis)
            if(powers[axis])term*=scalarPower(ring,point[axis],powers[axis]);
        value+=term;
        checkCoefficient(value);
        ring.context.tick();
    }
    return value;
}

Rational partial(Ring& ring,Polynomial polynomial,const Point& point,
                 unsigned x,unsigned y,unsigned parameter=0) {
    const std::array order{x,y,parameter};
    for(std::size_t axis=0;axis<order.size();++axis)
        for(unsigned i=0;i<order[axis];++i)polynomial=ring.derivative(polynomial,axis);
    return evaluate(ring,polynomial,point);
}

Rational closed(Ring& ring,const Json& entry) {
    const auto polynomial=ring.polynomial(entry);
    if(!constantPolynomial(polynomial))throw Error(1,"Use exact rational Hopf candidate coordinates.");
    return constantCoefficient(polynomial);
}

struct Jet {
    Rational uu,uv,vv,uuu,uuv,uvv,vvv;
};

Jet transformedJet(Ring& ring,const std::vector<Polynomial>& field,const Point& point,
                   const Rational& a,const Rational& c,bool second) {
    auto output=ring.zero();
    if(second)ring.addScaled(output,field[1],{},1/c);
    else {
        output=field[0];
        ring.addScaled(output,field[1],{},-a/c);
    }
    const auto xx=partial(ring,output,point,2,0),xy=partial(ring,output,point,1,1);
    const auto yy=partial(ring,output,point,0,2),xxx=partial(ring,output,point,3,0);
    const auto xxy=partial(ring,output,point,2,1),xyy=partial(ring,output,point,1,2);
    const auto yyy=partial(ring,output,point,0,3);
    return {xx,a*xx+c*xy,a*a*xx+2*a*c*xy+c*c*yy,
        xxx,a*xxx+c*xxy,a*a*xxx+2*a*c*xxy+c*c*xyy,
        a*a*a*xxx+3*a*a*c*xxy+3*a*c*c*xyy+c*c*c*yyy};
}

Json certify(Ring& ring,const Json& request) {
    const auto& raw=request.at("point");
    if(ring.ids.size()!=3||ring.context.complex()||ring.context.approximate()||
       !raw.is_array()||raw.size()!=2)
        throw Error(1,"Use two exact real state coordinates, one parameter and a two-entry candidate point.");
    const auto field=ring.polynomials(request.at("entries"),2);
    if(field.size()!=2)throw Error(1,"A planar Hopf certificate requires two vector field components.");
    const Point point{closed(ring,raw[0]),closed(ring,raw[1]),closed(ring,request.at("parameter_value"))};
    if(ring.context.approximate()||!ring.context.conditions().empty())
        throw Error(1,"Use unconditional exact rational polynomials and candidate coordinates.");

    auto report=status("exact_candidate_checks","local_planar_nondegenerate_hopf");
    report["hopf_certified"]=0;
    report["criticality"]="unresolved";
    report["cycle_parameter_direction"]=0;
    report["cycle_stability"]="unresolved";
    report["candidate"]={point[0].str(),point[1].str(),point[2].str()};
    const auto equilibriumX=evaluate(ring,field[0],point),equilibriumY=evaluate(ring,field[1],point);
    report["equilibrium_residual"]={equilibriumX.str(),equilibriumY.str()};
    if(equilibriumX!=0||equilibriumY!=0) {
        report["hopf_status"]="not_equilibrium";
        return report;
    }
    const auto a=partial(ring,field[0],point,1,0),b=partial(ring,field[0],point,0,1);
    const auto c=partial(ring,field[1],point,1,0),d=partial(ring,field[1],point,0,1);
    const Rational trace=a+d,det=a*d-b*c;
    checkCoefficient(det);
    report["jacobian"]={a.str(),b.str(),c.str(),d.str()};
    report["trace"]=trace.str();
    report["determinant"]=det.str();
    if(trace!=0||det<=0) {
        report["hopf_status"]="no_nonzero_imaginary_pair";
        return report;
    }
    if(c==0)throw Error(4,"The real Hopf basis [e1,J*e1] unexpectedly lost rank.");
    const auto fp=partial(ring,field[0],point,0,0,1),gp=partial(ring,field[1],point,0,0,1);
    const Rational xp=(b*gp-d*fp)/det,yp=(c*fp-a*gp)/det;
    if(a*xp+b*yp+fp!=0||c*xp+d*yp+gp!=0)
        throw Error(4,"The equilibrium tangent failed the exact differentiated identity.");
    report["equilibrium_parameter_tangent"]={xp.str(),yp.str()};
    auto tracePolynomial=ring.derivative(field[0],0);
    ring.addScaled(tracePolynomial,ring.derivative(field[1],1),{},1);
    const Rational crossing=(partial(ring,tracePolynomial,point,0,0,1)+
        partial(ring,tracePolynomial,point,1,0)*xp+partial(ring,tracePolynomial,point,0,1)*yp)/2;

    // In the chart [e1,J*e1] the linear part is (u',v')=(-det*v,u).
    // Substituting w=sqrt(det)*v makes it a rotation; the square roots
    // cancel in the physical-time cubic coefficient of that chart.
    const auto f=transformedJet(ring,field,point,a,c,false);
    const auto g=transformedJet(ring,field,point,a,c,true);
    const Rational cubic=f.uuu+g.uuv+(f.uvv+g.vvv)/det;
    const Rational quadratic=f.uv*(f.uu+f.vv/det)/det-g.uv*(g.uu+g.vv/det)-
        f.uu*g.uu+f.vv*g.vv/(det*det);
    const Rational radial=(cubic+quadratic)/16;
    checkCoefficient(crossing);
    checkCoefficient(radial);
    report["frequency_squared"]=det.str();
    report["eigenvalue_crossing"]=crossing.str();
    report["radial_cubic"]=radial.str();
    report["entries"]={det.str(),crossing.str(),radial.str()};
    report["rows"]=1;
    report["columns"]=3;
    if(crossing==0||radial==0) {
        report["hopf_status"]=crossing==0?"degenerate_crossing":"degenerate_cubic";
        return report;
    }
    report["hopf_certified"]=1;
    report["hopf_status"]="certified_local_hopf";
    report["criticality"]=radial<0?"supercritical":"subcritical";
    report["cycle_stability"]=radial<0?"stable":"unstable";
    report["cycle_parameter_direction"]=(radial<0)==(crossing>0)?1:-1;
    report["verification"]="exact_planar_hopf_conditions";
    return report;
}

} // namespace planar_hopf
