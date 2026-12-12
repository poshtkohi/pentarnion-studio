% The mixed coefficient generator has eight distinct rows that repeat by ID.
import "coefficient-model.p" as science;
matrix serial=zeros(8,9);
for (band=1:8) {
    record point=science.integrate_candidate(band,1);
    assert(point.status=="succeeded");
    serial(band,:)=[point.coefficients(1),point.coefficients(2),
        coeff(point.endpoint,0),coeff(point.endpoint,1),coeff(point.endpoint,2),
        coeff(point.endpoint,3),coeff(point.endpoint,4),point.steps,point.rhs_evaluations];
}
writematrix(serial,"serial-mixed-reference.csv");
