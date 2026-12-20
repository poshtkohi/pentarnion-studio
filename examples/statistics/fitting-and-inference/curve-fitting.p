% Fit a line with a compiled native model and its analytic Jacobian.
native function real line_model(real intercept,real slope,real x){
    return intercept+slope*x;
}
vector xdata=0:4;
vector ydata=[1.1,2.8,5.1,7.2,8.8];
record fit=curvefit(line_model,[0,0],xdata,ydata,
    options(method="lm",jacobian="analytic",covariance=1));
assert(fit.converged && fit.covariance_valid);
assert(norm(fit.x-[1.04,1.98])<1e-7);
display("Least-squares coefficients:",fit.x);
display("Residuals:",fit.residuals);
display("Local parameter covariance:",fit.covariance);
display("Covariance assumption:",fit.covariance_assumption);

% A robust Huber loss limits the influence of one extreme observation.
native function real location_model(real location,real x){
    return location;
}
record robust=curvefit(location_model,0.0,xdata,[1,1,1,1,100],
    options(loss="huber",loss_scale=1.0));
assert(robust.converged);
assert(abs(robust.x-1.25)<1e-5);
display("Huber robust location:",robust.x);