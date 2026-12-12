% Check a nonintegral dimension with the original exact numerator and denominator.
native function real transformed_area(real area) { return cbrt(area); }
record area_report=unitcheck(transformed_area,options(area="m^2"));
assert(area_report.result_numerators(1,1)==2 && area_report.result_denominators(1,1)==3);
assert(area_report.jacobian_numerators(1,1)==-4 && area_report.jacobian_denominators(1,1)==3);

% Use one characteristic magnitude per model state and one time scale.
ode two_decay(t,real h,real v;real slow,real fast) {
    h'=-slow*h;
    v'=-fast*v;
}
record annotations=options(t="s",h="m^(1/2)",v="m/s",slow="s^-1",fast="s^-1");
record report=unitcheck(two_decay,annotations,options(state_scales=[2;100],time_scale=4,relative_tolerance=0.000001));
assert(report.result_numerators(1,1)==1 && report.result_denominators(1,1)==2);
assert(report.result_numerators(1,3)==-1 && report.result_denominators(1,3)==1);
assert(report.scale_advice.derivative_scales==[0.5;25]);
assert(abs(report.scale_advice.conservative_scalar_atol-0.000002)<1e-14);
display("Exact dimension numerators",report.result_numerators);
display("Exact dimension denominators",report.result_denominators);
display("Characteristic tolerance targets",report.scale_advice.absolute_tolerance_targets);
