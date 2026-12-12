syms x y z w s a b c d real;
symbolic_matrix geometry_metric=[1,0,0,0;0,x^2,0,0;0,0,1,0;0,0,0,1];
record geometry_report=sympoly("metric_geometry",geometry_metric,[x;y;z;w],
    options(path=[s;0;0;0],parameter=s,chart=[x;y+x^2;z;w],
        inverse=[a;b-a^2;c;d],target=[a;b;c;d]));
assert(geometry_report.dimension==4 && geometry_report.flat==1);
assert(geometry_report.transport_verified==1 && geometry_report.chart_inverse_verified==1);
symbolic path_entry=geometry_report.transport_generator(2,2);
symbolic path_value=vpa(path_entry,70,options(s="1/3"));
assert(evalf(path_value)==-3);
symbolic chart_entry=geometry_report.chart_metric(1,2);
symbolic chart_value=vpa(chart_entry,70,options(a="1/3"));
assert(abs(evalf(chart_value)+2/27)<1e-15);
mathdisplay(geometry_report.transport_generator);
mathdisplay(geometry_report.chart_metric);
mathdisplay(path_value);
