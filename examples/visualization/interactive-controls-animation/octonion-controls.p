% First run creates a figure panel in a script and inline controls in a worksheet.
% The two products have opposite e6 coefficients at t=0 when phase=0 and gain=1.
function void draw_octonion(real gain, real phase, integer samples, boolean overlay, string word) {
    algebra O = builtin_algebra("octonion");
    matrix t = linspace(0,6.283185307179586,samples);
    matrix chosen = zeros(1,samples);
    matrix other = zeros(1,samples);
    for (n=1:samples) {
        element<O> p = cos(t(n)+phase)*O.e3 + sin(t(n)+phase)*O.e6;
        element<O> left = (O.e1*p)*O.e4;
        element<O> right = O.e1*(p*O.e4);
        if (word=="left") {
            chosen(n)=gain*coeff(left,6); other(n)=gain*coeff(right,6);
        } else {
            chosen(n)=gain*coeff(right,6); other(n)=gain*coeff(left,6);
        }
    }
    if (gain==1 && phase==0) { assert(chosen(1)==-other(1) && abs(chosen(1))==1); }
    figure(41);
    plotstyle(options(font_family="serif",font_size=12,line_width=2.1,
        colors=[0.08,0.44,0.42;0.67,0.31,0.19],legend_visible=0));
    hold("off"); plot(t,chosen);
    if (overlay) { hold("on"); plot(t,other); hold("off"); }
    title("Octonion products"); xlabel("t"); ylabel("e6 coefficient");
}

real gain=1.0;
real phase=0.0;
integer samples=101;
boolean overlay=false;
string word="left";
figure(41,"Name","Ordered octonion products");
record panel=uipanel("octonions",41,options(placement="auto",persist=true,theme="paper",accent="#147D75",title="Octonion products"));
uislider(panel,"gain",gain,options(label="Amplitude",min=0.0,max=2.0,step=0.05,update="drag"));
uislider(panel,"phase",phase,options(label="Phase",min=0.0,max=6.0,step=0.1,update="release"));
uislider(panel,"samples",samples,options(label="Samples",min=21,max=201,step=2,update="run"));
uicheckbox(panel,"overlay",overlay,options(label="Show other grouping"));
uidropdown(panel,"word",word,options(left="left",right="right"),
    options(label="Product",labels=options(left="(e1*p)*e4",right="e1*(p*e4)")));
uibutton(panel,"apply",options(label="Run",role="run"));
uion(panel,@draw_octonion);
uishow(panel);
% Bindings now contain restored applied values, and staged slider edits stay pending.
draw_octonion(gain,phase,samples,overlay,word);
