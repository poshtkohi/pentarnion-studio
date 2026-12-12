% ThreeBody  |  Pentarnion gravity in five dimensions
% Open project.pprj, open this file and press F5. All quantities are dimensionless.
% F5 plays the continuous trajectory. The figure control makes a new movie at a chosen duration.
% The optional diagnostics compare the same initial conditions in the Newtonian limit.
use_algebra("A_gamma", gamma=1);

% Model settings. eta=1 selects the associator interaction; eta=0 is its Kepler limit.
real coupling = 1.0;
real regularization = 2.0;
real strength = sqrt(regularization);
real finishTime = 500.0;        % Physical integration horizon in model time units.
real sampleInterval = 0.1;
boolean showDiagnostics = false;   % Open the optional four-panel diagnostics figure.
real playbackSeconds = 500.0;   % Wall-clock length, independent of the physical horizon.
real trailTime = 8.5;           % Length of the highlighted path in model time units.
real movieFps = 12.0;
assert(regularization > 0 && coupling >= 0, "Choose epsilon > 0 and eta >= 0.");
assert(finishTime > 0 && sampleInterval > 0, "Time and sample interval must be positive.");

record capabilities = uicapabilities();
assert(capabilities.available && capabilities.player && capabilities.trajectory_movies,
       "Use an up-to-date desktop Studio with trajectory playback and Interactive Controls and Animation enabled, then press F5.");
assert(playbackSeconds >= 1 && movieFps >= 1 && movieFps <= 60 && trailTime >= 0,
       "Set a positive playback duration and 1 to 60 frames per second.");
parlimits(options(operations=10000000));

% Work in the Euclidean metric of the ordered basis (1,i,j,k,ell).
function real tripleDot(pentarnion leftValue, pentarnion rightValue) {
    return scalar(conj(leftValue)*rightValue);
}
function pentarnion tripleUnit(pentarnion value) {
    return value / sqrt(norm2(value));
}
% Each row is one sampled Pentarnion. Elementwise products preserve brackets.
function matrix triplePotential(pentarnionmatrix separations, pentarnion anchor,
                               real epsValue, real betaValue, real etaValue) {
    pentarnionmatrix word = ((anchor .* separations) .* separations)
                          - (anchor .* (separations .* separations));
    matrix radiiSquared = norm2(separations);
    return -betaValue .* sqrt(radiiSquared) ./ sqrt(etaValue .* norm2(word)
                                            + epsValue .* (radiiSquared .^ 2));
}
function real triplePeak(matrix values) {
    matrix peakValue = max(abs(values(:)));
    return peakValue(1);
}
function matrix tripleView(pentarnionmatrix points, pentarnion basisX,
                          pentarnion basisY, pentarnion basisZ) {
    return [scalar(conj(basisX) .* points), scalar(conj(basisY) .* points),
            scalar(conj(basisZ) .* points)];
}

% The player builds each frame from saved samples when it is needed.
function void triplePlay(real seconds, matrix timestamps, matrix positions, matrix reference,
                         real fps, real recent) {
    record film=moviecreate(32,options(times=timestamps,tracks=positions,reference_tracks=reference,
                          fps=fps,duration_seconds=seconds,trail_time=recent));
    movieplay(film);
}

% Native equations. For a pair R let Q=[A,R,R], D=eta*|Q|^2+eps*|R|^4.
% U=-beta*|R|/sqrt(D). The complete pair force equals
% beta*((eta*|Q|^2-eps*|R|^4)*R - eta*|R|^2*(DQ)^T Q) / (|R|*D^(3/2)).
% Its adjoint has components <Q,[A,e,R]+[A,R,e]>. The e=1 component vanishes.
% The native ode grammar takes derivative expressions directly.

% dab=Pa-Pb. wab is the time-integrated force on a from b, with the
% initial offset (Va(0)-Vb(0))/3. For three unit masses in the COM frame,
% V1=w12+w13, V2=-w12+w23, V3=-w13-w23. Subtraction gives dab' below.
% This form evaluates each pair law once and preserves action and reaction.

ode orbit3(t, pentarnion d12, pentarnion d13, pentarnion d23,
            pentarnion w12, pentarnion w13, pentarnion w23;
            pentarnion axisA, real eps, real beta, real eta) {
  d12'=2.0*w12 + w13 - w23;
  d13'=w12 + 2.0*w13 + w23;
  d23'=-w12 + w13 + 2.0*w23;
  w12'=beta * (
         (eta*norm2(associator(axisA,d12,d12)) - eps*norm2(d12)^2)*d12
       - eta*norm2(d12)*pent([0,
          scalar(conj(associator(axisA,d12,d12)) *
                 (associator(axisA,i,d12) + associator(axisA,d12,i))),
          scalar(conj(associator(axisA,d12,d12)) *
                 (associator(axisA,j,d12) + associator(axisA,d12,j))),
          scalar(conj(associator(axisA,d12,d12)) *
                 (associator(axisA,k,d12) + associator(axisA,d12,k))),
          scalar(conj(associator(axisA,d12,d12)) *
                 (associator(axisA,ell,d12) + associator(axisA,d12,ell)))]))
       / (sqrt(norm2(d12)) * sqrt(eta*norm2(associator(axisA,d12,d12)) + eps*norm2(d12)^2)^3);
  w13'=beta * (
         (eta*norm2(associator(axisA,d13,d13)) - eps*norm2(d13)^2)*d13
       - eta*norm2(d13)*pent([0,
          scalar(conj(associator(axisA,d13,d13)) *
                 (associator(axisA,i,d13) + associator(axisA,d13,i))),
          scalar(conj(associator(axisA,d13,d13)) *
                 (associator(axisA,j,d13) + associator(axisA,d13,j))),
          scalar(conj(associator(axisA,d13,d13)) *
                 (associator(axisA,k,d13) + associator(axisA,d13,k))),
          scalar(conj(associator(axisA,d13,d13)) *
                 (associator(axisA,ell,d13) + associator(axisA,d13,ell)))]))
       / (sqrt(norm2(d13)) * sqrt(eta*norm2(associator(axisA,d13,d13)) + eps*norm2(d13)^2)^3);
  w23'=beta * (
         (eta*norm2(associator(axisA,d23,d23)) - eps*norm2(d23)^2)*d23
       - eta*norm2(d23)*pent([0,
          scalar(conj(associator(axisA,d23,d23)) *
                 (associator(axisA,i,d23) + associator(axisA,d23,i))),
          scalar(conj(associator(axisA,d23,d23)) *
                 (associator(axisA,j,d23) + associator(axisA,d23,j))),
          scalar(conj(associator(axisA,d23,d23)) *
                 (associator(axisA,k,d23) + associator(axisA,d23,k))),
          scalar(conj(associator(axisA,d23,d23)) *
                 (associator(axisA,ell,d23) + associator(axisA,d23,ell)))]))
       / (sqrt(norm2(d23)) * sqrt(eta*norm2(associator(axisA,d23,d23)) + eps*norm2(d23)^2)^3);
}

% First inward crossing by any pair stops the calculation.
function [real near12, real near13, real near23] tripleApproach(real t, pentarnion d12, pentarnion d13, pentarnion d23,
                             pentarnion w12, pentarnion w13, pentarnion w23,
                             pentarnion axisA, real eps, real beta, real eta) {
    return norm2(d12)-0.025^2, norm2(d13)-0.025^2, norm2(d23)-0.025^2;
}

% Construct an orthonormal viewing frame; all five components enter the equations.
pentarnion anchor = tripleUnit(i + 0.4*j - 0.3*k + 0.2*ell);
pentarnion radial = tripleUnit(pent([0.35,0.45,-0.30,0.60,0.47]));
pentarnion seedY = pent([-0.40,0.65,0.50,0.20,-0.35]);
pentarnion tangent = tripleUnit(seedY - tripleDot(seedY,radial)*radial);
pentarnion seedZ = pent([0.48,-0.22,0.80,-0.37,0.16]);
pentarnion transverse = tripleUnit(seedZ - tripleDot(seedZ,radial)*radial
                                      - tripleDot(seedZ,tangent)*tangent);

% The inner binary has separation 0.95. The third body starts at distance
% 4.5 from its barycentre, in an orbit inclined to the inner orbital plane.
pentarnion seedW = pent([0.30,0.25,-0.15,-0.60,0.71]);
pentarnion fourthDir = tripleUnit(seedW - tripleDot(seedW,radial)*radial
                                  - tripleDot(seedW,tangent)*tangent
                                  - tripleDot(seedW,transverse)*transverse);
pentarnion innerGap = 0.95*radial;
pentarnion innerRate = sqrt(2.0/0.95)*tangent;
pentarnion outerGap = 4.5*(cos(0.55)*radial + sin(0.55)*transverse);
pentarnion outerRate = sqrt(3.0/4.5)*(cos(0.40)*tangent + sin(0.40)*fourthDir);
pentarnion gap13 = innerGap/2.0 - outerGap;
pentarnion gap23 = -innerGap/2.0 - outerGap;
pentarnion impulse12 = innerRate/3.0;
pentarnion impulse13 = (innerRate/2.0 - outerRate)/3.0;
pentarnion impulse23 = (-innerRate/2.0 - outerRate)/3.0;

% The native explicit Runge-Kutta solver controls internal steps; the output grid is for display.
solution field = odesolve(orbit3, d12=innerGap, d13=gap13, d23=gap23,
    w12=impulse12, w13=impulse13, w23=impulse23,
    axisA=anchor, eps=regularization, beta=strength, eta=coupling,
    t0=0, t1=finishTime, sample_step=sampleInterval, max_step=0.15,
    method="erk", rtol=1e-10, atol=1e-12,
    events=@tripleApproach, event_direction=-1, event_terminal=1);

% Reconstruct centre-of-mass positions from the native solution.
pentarnionmatrix rel12 = field.d12(:);
pentarnionmatrix rel13 = field.d13(:);
pentarnionmatrix rel23 = field.d23(:);
pentarnionmatrix pImpulse12 = field.w12(:);
pentarnionmatrix pImpulse13 = field.w13(:);
pentarnionmatrix pImpulse23 = field.w23(:);

pentarnionmatrix bodyOne = (rel12 + rel13)/3.0;
pentarnionmatrix bodyTwo = (-rel12 + rel23)/3.0;
pentarnionmatrix bodyThree = (-rel13 - rel23)/3.0;
matrix totalEnergy = 0.5*(norm2(pImpulse12+pImpulse13) + norm2(-pImpulse12+pImpulse23)
                         + norm2(-pImpulse13-pImpulse23))
                   + triplePotential(rel12,anchor,regularization,strength,coupling)
                   + triplePotential(rel13,anchor,regularization,strength,coupling)
                   + triplePotential(rel23,anchor,regularization,strength,coupling);
matrix modelTime = field.t(:);
matrix separation12 = sqrt(norm2(rel12));
matrix modelDrift = totalEnergy-totalEnergy(1);
display("Final simulation time", modelTime(end));
display("Initial scalar energy and maximum absolute drift", totalEnergy(1), max(abs(modelDrift)));
display("Sampled distance range, bodies 1 and 2", min(separation12), max(separation12));
matrix separation13 = sqrt(norm2(rel13));
matrix separation23 = sqrt(norm2(rel23));
display("Sampled distance range, bodies 1 and 3", min(separation13), max(separation13));
display("Sampled distance range, bodies 2 and 3", min(separation23), max(separation23));
display("Maximum closure residual |R12 + R23 - R13|",max(sqrt(norm2(rel12+rel23-rel13))));
matrix trackOne = tripleView(bodyOne,radial,tangent,transverse);
matrix trackTwo = tripleView(bodyTwo,radial,tangent,transverse);
matrix trackThree = tripleView(bodyThree,radial,tangent,transverse);

% The control shares initial conditions. Movie coordinates are three fixed projections of the 5D state.
solution control = odesolve(orbit3, d12=innerGap, d13=gap13, d23=gap23,
    w12=impulse12, w13=impulse13, w23=impulse23,
    axisA=anchor, eps=regularization, beta=strength, eta=0.0,
    t0=0, t1=finishTime, sample_step=sampleInterval, max_step=0.15,
    method="erk", rtol=1e-10, atol=1e-12,
    events=@tripleApproach, event_direction=-1, event_terminal=1);
pentarnionmatrix newton12 = control.d12(:);
pentarnionmatrix newton13 = control.d13(:);
pentarnionmatrix newton23 = control.d23(:);
pentarnionmatrix cImpulse12 = control.w12(:);
pentarnionmatrix cImpulse13 = control.w13(:);
pentarnionmatrix cImpulse23 = control.w23(:);

pentarnionmatrix referenceOne = (newton12 + newton13)/3.0;
pentarnionmatrix referenceTwo = (-newton12 + newton23)/3.0;
pentarnionmatrix referenceThree = (-newton13 - newton23)/3.0;
matrix referenceEnergy = 0.5*(norm2(cImpulse12+cImpulse13) + norm2(-cImpulse12+cImpulse23)
                         + norm2(-cImpulse13-cImpulse23))
                   + triplePotential(newton12,anchor,regularization,strength,0.0)
                   + triplePotential(newton13,anchor,regularization,strength,0.0)
                   + triplePotential(newton23,anchor,regularization,strength,0.0);
matrix controlTime=control.t(:);
matrix control12=sqrt(norm2(newton12));
matrix controlDrift=referenceEnergy-referenceEnergy(1);
display("Newtonian control: final time and maximum absolute energy drift",controlTime(end),max(abs(controlDrift)));
matrix baseOne = tripleView(referenceOne,radial,tangent,transverse);
matrix baseTwo = tripleView(referenceTwo,radial,tangent,transverse);
matrix baseThree = tripleView(referenceThree,radial,tangent,transverse);

matrix positions=[trackOne,trackTwo,trackThree];
matrix reference=[baseOne,baseTwo,baseThree];
real viewRadius=0.0;
viewRadius=max(viewRadius,1.08*triplePeak(trackOne));
viewRadius=max(viewRadius,1.08*triplePeak(baseOne));
viewRadius=max(viewRadius,1.08*triplePeak(trackTwo));
viewRadius=max(viewRadius,1.08*triplePeak(baseTwo));
viewRadius=max(viewRadius,1.08*triplePeak(trackThree));
viewRadius=max(viewRadius,1.08*triplePeak(baseThree));
assert(length(modelTime)>=2,"At least two saved states are needed for a trajectory movie.");
figure(32,"Name","Three-body orbit controls","NumberTitle","off");
clf;
% This static figure provides the camera and axes for the independent movie window.
plot3(trackOne(:,1),trackOne(:,2),trackOne(:,3)); hold("on");
plot3(trackTwo(:,1),trackTwo(:,2),trackTwo(:,3));
plot3(trackThree(:,1),trackThree(:,2),trackThree(:,3));
hold("off"); plotstyle(options(colors=[0.08,0.49,0.72;0.82,0.38,0.08;0.54,0.31,0.70]));
axis([-viewRadius,viewRadius,-viewRadius,viewRadius,-viewRadius,viewRadius]);
axis("equal"); grid("on"); title("Three-body Pentarnion trajectories");
xlabel("Radial"); ylabel("Tangent"); zlabel("Normal");
figcamera(32,1,options(azimuth=-37,elevation=27));

real selectedSeconds=playbackSeconds;
callback playDuration=@(real seconds)=>triplePlay(seconds,modelTime,positions,reference,movieFps,trailTime);
record panel=uipanel("tripleMovie",32,options(title="Trajectory playback",theme="studio",placement="figure"));
uislider(panel,"seconds",selectedSeconds,options(label="Playback length (seconds)",min=1.0,
             max=max(3600.0,playbackSeconds),step=1.0,update="run"));
uibutton(panel,"apply",options(label="Open movie at this duration",role="run"));
uion(panel,@playDuration);
uishow(panel);
if (showDiagnostics) {
    % Both views use the same orthonormal axes and physical scale.
    real dashboardRadius = 1.05*max(triplePeak(trackOne),triplePeak(baseOne));
    
    dashboardRadius = max(dashboardRadius,1.05*max(triplePeak(trackTwo),triplePeak(baseTwo)));
    dashboardRadius = max(dashboardRadius,1.05*max(triplePeak(trackThree),triplePeak(baseThree)));
    matrix viewLimits = [-dashboardRadius,dashboardRadius,-dashboardRadius,dashboardRadius,-dashboardRadius,dashboardRadius];
    record orbitStyle = options(colors=[0.05,0.43,0.55; 0.86,0.41,0.14; 0.47,0.33,0.69],line_width=1.4);
    figure(31,"Name","Three-body Pentarnion gravity","NumberTitle","off");
    clf;
    
    subplot(2,2,1);
    plot3(trackOne(:,1),trackOne(:,2),trackOne(:,3)); hold("on");
    plot3(trackTwo(:,1),trackTwo(:,2),trackTwo(:,3));
    plot3(trackThree(:,1),trackThree(:,2),trackThree(:,3));
    hold("off"); plotstyle(orbitStyle); axis(viewLimits); axis("equal"); grid("on");
    title("Pentarnion interaction"); xlabel("Initial radial"); ylabel("Initial tangent"); zlabel("Transverse");
    legend("Body 1","Body 2","Body 3");
    subplot(2,2,2);
    plot3(baseOne(:,1),baseOne(:,2),baseOne(:,3)); hold("on");
    plot3(baseTwo(:,1),baseTwo(:,2),baseTwo(:,3));
    plot3(baseThree(:,1),baseThree(:,2),baseThree(:,3));
    hold("off"); plotstyle(orbitStyle); axis(viewLimits); axis("equal"); grid("on");
    title("Newtonian control"); xlabel("Initial radial"); ylabel("Initial tangent"); zlabel("Transverse");
    legend("Body 1","Body 2","Body 3");
    subplot(2,2,3);
    plot(modelTime,separation12); hold("on");
    plot(modelTime,separation13); plot(modelTime,separation23); hold("off");
    legend("1 to 2","1 to 3","2 to 3");
    plotstyle(orbitStyle); grid("on"); title("Pair separation in five dimensions");
    xlabel("Time"); ylabel("Distance");
    subplot(2,2,4);
    plot(modelTime,modelDrift); hold("on"); plot(controlTime,controlDrift); hold("off");
    plotstyle(orbitStyle); grid("on"); legend("Pentarnion","Newtonian");
    title("Conservation of total energy"); xlabel("Time"); ylabel("E(t) - E(0)");
}
triplePlay(playbackSeconds,modelTime,positions,reference,movieFps,trailTime);
