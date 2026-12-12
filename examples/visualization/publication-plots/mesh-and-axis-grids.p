% Two Gaussian peaks form a surface with both positive and negative heights.
matrix x=0:25;
matrix y=0:30;
matrix height=zeros(numel(y),numel(x));
for (row=1:numel(y)) {
    for (column=1:numel(x)) {
        real u=x(column);
        real v=y(row);
        real peak=((u-8)^2+(v-20)^2)/20;
        real valley=((u-17)^2+(v-11)^2)/16;
        height(row,column)=8*exp(-peak)-6*exp(-valley);
    }
}

figure(43,"Name","Wireframe and cross-section","NumberTitle","off");
subplot(1,2,1);
mesh(x,y,height);
axis([0,25,0,30,-7,10]);
grid("on");
plotstyle(options(line_width=1.1,legend_visible=0));
figcamera(43,1,options(azimuth=-40,elevation=27));
title("Height-coloured wireframe");
xlabel("$x$");
ylabel("$y$");
zlabel("$z$");

subplot(1,2,2);
plot(x,height(16,:));
axis([0,25,-7,10]);
grid("on");
plotstyle(options(legend_visible=0));
title("Cross-section at y = 15");
xlabel("$x$");
ylabel("$z(x,15)$");
