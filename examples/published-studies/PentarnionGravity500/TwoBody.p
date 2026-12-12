% TwoBody  |  Pentarnion gravity in five dimensions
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
function real binaryDot(pentarnion leftValue, pentarnion rightValue) {
    return scalar(conj(leftValue)*rightValue);
}
function pentarnion binaryUnit(pentarnion value) {
    return value / sqrt(norm2(value));
}
% Each row is one sampled Pentarnion. Elementwise products preserve brackets.
function matrix binaryPotential(pentarnionmatrix separations, pentarnion anchor,
                               real epsValue, real betaValue, real etaValue) {
    pentarnionmatrix word = ((anchor .* separations) .* separations)
                          - (anchor .* (separations .* separations));
    matrix radiiSquared = norm2(separations);
    return -betaValue .* sqrt(radiiSquared) ./ sqrt(etaValue .* norm2(word)
                                            + epsValue .* (radiiSquared .^ 2));
}
function real binaryPeak(matrix values) {
    matrix peakValue = max(abs(values(:)));
    return peakValue(1);
}
function matrix binaryView(pentarnionmatrix points, pentarnion basisX,
                          pentarnion basisY, pentarnion basisZ) {
    return [scalar(conj(basisX) .* points), scalar(conj(basisY) .* points),
            scalar(conj(basisZ) .* points)];
}

% The player builds each frame from saved samples when it is needed.
function void binaryPlay(real seconds, matrix timestamps, matrix positions, matrix reference,
                         real fps, real recent) {
    record film=moviecreate(22,options(times=timestamps,tracks=positions,reference_tracks=reference,
                          fps=fps,duration_seconds=seconds,trail_time=recent));
    movieplay(film);
}

% Native equations. For a pair R let Q=[A,R,R], D=eta*|Q|^2+eps*|R|^4.
% U=-beta*|R|/sqrt(D). The complete pair force equals
% beta*((eta*|Q|^2-eps*|R|^4)*R - eta*|R|^2*(DQ)^T Q) / (|R|*D^(3/2)).
% Its adjoint has components <Q,[A,e,R]+[A,R,e]>. The e=1 component vanishes.
% The native ode grammar takes derivative expressions directly.

% sep=P1-P2, vel=V1-V2. Equal unit masses give sep''=2*F(sep).

ode orbit2(t, pentarnion sep, pentarnion vel;
           pentarnion axisA, real eps, real beta, real eta) {
  sep' = vel;
  vel' = 2.0 * (beta * (
         (eta*norm2(associator(axisA,sep,sep)) - eps*norm2(sep)^2)*sep
       - eta*norm2(sep)*pent([0,
          scalar(conj(associator(axisA,sep,sep)) *
                 (associator(axisA,i,sep) + associator(axisA,sep,i))),
          scalar(conj(associator(axisA,sep,sep)) *
                 (associator(axisA,j,sep) + associator(axisA,sep,j))),
          scalar(conj(associator(axisA,sep,sep)) *
                 (associator(axisA,k,sep) + associator(axisA,sep,k))),
          scalar(conj(associator(axisA,sep,sep)) *
                 (associator(axisA,ell,sep) + associator(axisA,sep,ell)))]))
       / (sqrt(norm2(sep)) * sqrt(eta*norm2(associator(axisA,sep,sep)) + eps*norm2(sep)^2)^3));
}

% Stop at a resolved close approach. The central singularity is left intact.
function real binaryApproach(real t, pentarnion sep, pentarnion vel,
                             pentarnion axisA, real eps, real beta, real eta) {
    return norm2(sep)-0.025^2;
}

% Construct an orthonormal viewing frame; all five components enter the equations.
pentarnion anchor = binaryUnit(i + 0.4*j - 0.3*k + 0.2*ell);
pentarnion radial = binaryUnit(pent([0.35,0.45,-0.30,0.60,0.47]));
pentarnion seedY = pent([-0.40,0.65,0.50,0.20,-0.35]);
pentarnion tangent = binaryUnit(seedY - binaryDot(seedY,radial)*radial);
pentarnion seedZ = pent([0.48,-0.22,0.80,-0.37,0.16]);
pentarnion transverse = binaryUnit(seedZ - binaryDot(seedZ,radial)*radial
                                      - binaryDot(seedZ,tangent)*tangent);

% Start at the reference ellipse's apocentre, with eccentricity 0.18.
pentarnion initialGap = 1.4*radial;
pentarnion initialRate = sqrt(2.0*(1.0-0.18)/1.4)*tangent;

% The native explicit Runge-Kutta solver controls internal steps; the output grid is for display.
solution field = odesolve(orbit2, sep=initialGap, vel=initialRate,
    axisA=anchor, eps=regularization, beta=strength, eta=coupling,
    t0=0, t1=finishTime, sample_step=sampleInterval, max_step=0.15,
    method="erk", rtol=1e-10, atol=1e-12,
    events=@binaryApproach, event_direction=-1, event_terminal=1);

% Reconstruct centre-of-mass positions from the native solution.
pentarnionmatrix rel12 = field.sep(:);
pentarnionmatrix relativeVel = field.vel(:);
pentarnionmatrix bodyOne = rel12/2.0;
pentarnionmatrix bodyTwo = -bodyOne;
matrix totalEnergy = norm2(relativeVel)/4.0 + binaryPotential(rel12,anchor,regularization,strength,coupling);
matrix modelTime = field.t(:);
matrix separation12 = sqrt(norm2(rel12));
matrix modelDrift = totalEnergy-totalEnergy(1);
display("Final simulation time", modelTime(end));
display("Initial scalar energy and maximum absolute drift", totalEnergy(1), max(abs(modelDrift)));
display("Sampled distance range, bodies 1 and 2", min(separation12), max(separation12));
matrix trackOne = binaryView(bodyOne,radial,tangent,transverse);
matrix trackTwo = binaryView(bodyTwo,radial,tangent,transverse);

% The control shares initial conditions. Movie coordinates are three fixed projections of the 5D state.
solution control = odesolve(orbit2, sep=initialGap, vel=initialRate,
    axisA=anchor, eps=regularization, beta=strength, eta=0.0,
    t0=0, t1=finishTime, sample_step=sampleInterval, max_step=0.15,
    method="erk", rtol=1e-10, atol=1e-12,
    events=@binaryApproach, event_direction=-1, event_terminal=1);
pentarnionmatrix newton12 = control.sep(:);
pentarnionmatrix newtonVel = control.vel(:);
pentarnionmatrix referenceOne = newton12/2.0;
pentarnionmatrix referenceTwo = -referenceOne;
matrix referenceEnergy = norm2(newtonVel)/4.0 + binaryPotential(newton12,anchor,regularization,strength,0.0);
matrix controlTime=control.t(:);
matrix control12=sqrt(norm2(newton12));
matrix controlDrift=referenceEnergy-referenceEnergy(1);
display("Newtonian control: final time and maximum absolute energy drift",controlTime(end),max(abs(controlDrift)));
pentarnionmatrix beyondPlane = rel12 - scalar(conj(radial).*rel12).*radial
                                      - scalar(conj(tangent).*rel12).*tangent;
pentarnionmatrix controlBeyond = newton12 - scalar(conj(radial).*newton12).*radial
                                      - scalar(conj(tangent).*newton12).*tangent;
display("Maximum distance from initial plane (model, Newtonian)",
        max(sqrt(norm2(beyondPlane))),max(sqrt(norm2(controlBeyond))));

matrix baseOne = binaryView(referenceOne,radial,tangent,transverse);
matrix baseTwo = binaryView(referenceTwo,radial,tangent,transverse);

matrix positions=[trackOne,trackTwo];
matrix reference=[baseOne,baseTwo];
real viewRadius=0.0;
viewRadius=max(viewRadius,1.08*binaryPeak(trackOne));
viewRadius=max(viewRadius,1.08*binaryPeak(baseOne));
viewRadius=max(viewRadius,1.08*binaryPeak(trackTwo));
viewRadius=max(viewRadius,1.08*binaryPeak(baseTwo));
assert(length(modelTime)>=2,"At least two saved states are needed for a trajectory movie.");
figure(22,"Name","Two-body orbit controls","NumberTitle","off");
clf;
% This static figure provides the camera and axes for the independent movie window.
plot3(trackOne(:,1),trackOne(:,2),trackOne(:,3)); hold("on");
plot3(trackTwo(:,1),trackTwo(:,2),trackTwo(:,3));
hold("off"); plotstyle(options(colors=[0.08,0.49,0.72;0.82,0.38,0.08;0.54,0.31,0.70]));
axis([-viewRadius,viewRadius,-viewRadius,viewRadius,-viewRadius,viewRadius]);
axis("equal"); grid("on"); title("Two-body Pentarnion trajectories");
xlabel("Radial"); ylabel("Tangent"); zlabel("Normal");
figcamera(22,1,options(azimuth=-37,elevation=27));

real selectedSeconds=playbackSeconds;
callback playDuration=@(real seconds)=>binaryPlay(seconds,modelTime,positions,reference,movieFps,trailTime);
record panel=uipanel("binaryMovie",22,options(title="Trajectory playback",theme="studio",placement="figure"));
uislider(panel,"seconds",selectedSeconds,options(label="Playback length (seconds)",min=1.0,
             max=max(3600.0,playbackSeconds),step=1.0,update="run"));
uibutton(panel,"apply",options(label="Open movie at this duration",role="run"));
uion(panel,@playDuration);
uishow(panel);
if (showDiagnostics) {
    % Both views use the same orthonormal axes and physical scale.
    real dashboardRadius = 1.05*max(binaryPeak(trackOne),binaryPeak(baseOne));
    
    dashboardRadius = max(dashboardRadius,1.05*max(binaryPeak(trackTwo),binaryPeak(baseTwo)));
    matrix viewLimits = [-dashboardRadius,dashboardRadius,-dashboardRadius,dashboardRadius,-dashboardRadius,dashboardRadius];
    record orbitStyle = options(colors=[0.05,0.43,0.55; 0.86,0.41,0.14; 0.47,0.33,0.69],line_width=1.4);
    figure(21,"Name","Two-body Pentarnion gravity","NumberTitle","off");
    clf;
    
    subplot(2,2,1);
    plot3(trackOne(:,1),trackOne(:,2),trackOne(:,3)); hold("on");
    plot3(trackTwo(:,1),trackTwo(:,2),trackTwo(:,3));
    hold("off"); plotstyle(orbitStyle); axis(viewLimits); axis("equal"); grid("on");
    title("Pentarnion interaction"); xlabel("Initial radial"); ylabel("Initial tangent"); zlabel("Transverse");
    legend("Body 1","Body 2");
    subplot(2,2,2);
    plot3(baseOne(:,1),baseOne(:,2),baseOne(:,3)); hold("on");
    plot3(baseTwo(:,1),baseTwo(:,2),baseTwo(:,3));
    hold("off"); plotstyle(orbitStyle); axis(viewLimits); axis("equal"); grid("on");
    title("Newtonian control"); xlabel("Initial radial"); ylabel("Initial tangent"); zlabel("Transverse");
    legend("Body 1","Body 2");
    subplot(2,2,3);
    plot(modelTime,separation12); hold("on");
    plot(controlTime,control12); hold("off");
    legend("Pentarnion","Newtonian");
    plotstyle(orbitStyle); grid("on"); title("Pair separation in five dimensions");
    xlabel("Time"); ylabel("Distance");
    subplot(2,2,4);
    plot(modelTime,modelDrift); hold("on"); plot(controlTime,controlDrift); hold("off");
    plotstyle(orbitStyle); grid("on"); legend("Pentarnion","Newtonian");
    title("Conservation of total energy"); xlabel("Time"); ylabel("E(t) - E(0)");
}
binaryPlay(playbackSeconds,modelTime,positions,reference,movieFps,trailTime);
