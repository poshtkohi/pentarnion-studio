% Active rotation of the pure quaternion i about the positive k-axis.
algebra H = builtin_algebra("quaternion");
real pi_value = acos(-1);
integer quarter_intervals = 60;
integer intervals = 4*quarter_intervals;
matrix samples = zeros(intervals + 1, 5);
real max_error = 0;
for (n = 1:intervals+1) {
    real theta = 2*pi_value*((n-1)/intervals);
    element<H> r = cos(theta/2) + sin(theta/2)*H.k;
    element<H> v = (r*H.i)*conj(r);
    samples(n,1) = theta;
    for (c = 0:3) {
        samples(n,c+2) = coeff(v,c);
    }
    element<H> reference = cos(theta)*H.i + sin(theta)*H.j;
    real difference = algebra_norm(v-reference);
    if (difference > max_error) { max_error = difference; }
}
integer quarter = quarter_intervals + 1;
assert(abs(samples(quarter,1) - pi_value/2) < 1e-14);
assert(abs(samples(quarter,3)) < 1e-14 && abs(samples(quarter,4)-1) < 1e-14);
assert(max_error < 1e-14);
display("Quarter-turn coefficients [1,i,j,k]", samples(quarter,2:5));
display("Full-turn coefficients [1,i,j,k]", samples(end,2:5));
display("Maximum Euclidean coefficient error", max_error);
writematrix(samples, "rotation-samples.csv", options(header="theta,scalar,i,j,k"));

% Draw the two measured direction vectors as arrows at their actual coordinates.
function void direction_arrow(real x, real y) {
    real dx = 0.10*x;
    real dy = 0.10*y;
    plot([0,x,x-dx-dy/2,x,x-dx+dy/2], [0,y,y-dy+dx/2,y,y-dy-dx/2]);
}
figure(1, "Name", "Quaternion rotation", "NumberTitle", "off");
subplot(1,2,1);
plot(samples(:,3), samples(:,4));
hold("on");
direction_arrow(samples(1,3), samples(1,4));
direction_arrow(samples(quarter,3), samples(quarter,4));
hold("off");
plotstyle(options(font_family="sans", font_size=14, line_width=2.0,
    colors=[0.42,0.48,0.51; 0.10,0.32,0.55; 0.72,0.27,0.11],
    legend_visible=false, context_visible=false, title_near_axes=true));
axis("equal"); xlim([-1.18,1.18]); ylim([-1.18,1.18]);
xlabel("i coefficient"); ylabel("j coefficient");

subplot(1,2,2);
matrix turns = samples(:,1)/(2*pi_value);
plot(turns, samples(:,3));
hold("on");
plot(turns, samples(:,4));
plot(turns, samples(:,5));
hold("off");
plotstyle(options(font_family="sans", font_size=14, line_width=2.0,
    colors=[0.10,0.32,0.55; 0.72,0.27,0.11; 0.21,0.45,0.37],
    context_visible=false, title_near_axes=true));
xlabel("Rotation angle (turns)"); ylabel("Coefficient");
xlim([0,1]); ylim([-1.18,1.18]);
legend("i","j","k", options(location="northeast", columns=3, font_size=13, box=0));
exportgraphics("quaternion-rotation.pdf", options(width_cm=17.5, height_cm=8.6,
    dpi=145, overwrite=1));
