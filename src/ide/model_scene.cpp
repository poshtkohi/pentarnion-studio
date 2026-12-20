#include "model_scene.hpp"
#include "model_gizmo.hpp"
#include <QKeyEvent>

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QIcon>
#include <QPixmap>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::ide {
using namespace mp::scene;
namespace {
enum Mode { Surface,Quality,SliceX,SliceY,SliceZ,Iso,Arrows,Streamlines,Paths,Deformed };
QString number(double x){return QString::number(x,'g',4);}
Point difference(Point a,Point b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
Point shifted(Point a,double t,Point b){return {a[0]+t*b[0],a[1]+t*b[1],a[2]+t*b[2]};}
double inner(Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double length(Point a){return std::sqrt(inner(a,a));}
QColor ramp(double t){
    static const QColor stops[]={{49,51,128},{27,114,171},{19,166,156},{116,203,112},{250,222,74}};
    double k=std::clamp(t,0.,1.)*4;
    int i=std::min(int(k),3);
    auto mix=[&](int a,int b){return int(std::lerp(double(a),double(b),k-i));};
    auto a=stops[i],b=stops[i+1];
    return {mix(a.red(),b.red()),mix(a.green(),b.green()),mix(a.blue(),b.blue())};
}
struct Camera {
    Point centre{},right{},up{},eye{};
    double scale=1,span=1;
    QPointF origin;
    QPointF project(Point p) const{
        Point r=difference(p,centre);
        return origin+QPointF(inner(r,right),-inner(r,up))*scale;
    }
    Point rayStart(QPointF screen) const{
        QPointF offset=(screen-origin)/scale;
        auto p=shifted(shifted(centre,offset.x(),right),-offset.y(),up);
        return shifted(p,span*2,eye);
    }
};
void drawArrow(QPainter& p,QPointF a,QPointF b,double tip){
    QLineF line(a,b);
    if(line.length()<1)return;
    p.drawLine(line);
    tip=std::min(tip,line.length()*0.45);
    QPointF s=(b-a)/line.length(),side(-s.y(),s.x());
    p.drawLine(b,b-tip*s+tip*.47*side);
    p.drawLine(b,b-tip*s-tip*.47*side);
}
}

struct ModelScene::Impl : QWidget {
    ModelScene& owner;
    std::optional<Geometry> geom;
    std::optional<BodyScene> cad;
    std::vector<std::size_t> owners;
    ModelGizmo* tool=nullptr;
    std::size_t active=noIndex;
    QComboBox* objects;
    QToolButton *isolate,*edges;
    QLabel* pickLabel;
    std::vector<Field> results;
    std::vector<Triangle> tris;
    std::vector<std::vector<Point>> curves;
    std::optional<Pick> picked;
    std::optional<Point> seed;
    Point probeOrigin{},probeRay{};
    Summary stats{};
    double vmin=0,vmax=1,fieldMin=0,fieldMax=1,zoom=1,yaw=0,pitch=0;
    QPointF pan,press,last;
    bool dragged=false;
    QComboBox *fields,*modes,*kinds;
    QSlider *level,*frames;
    QLabel *levelText,*timeText;
    QToolButton *play,*wire;
    QTimer ticker;
    QString kind="region";
    Mode mode=Surface;
    View view;
    int current=-1;

    explicit Impl(ModelScene& o):QWidget(&o),owner(o){
        setObjectName("modelViewport");
        setAccessibleName(tr("Model viewport"));
        setToolTip(tr("Click to select. Drag to rotate in 3D. Right-drag to pan. Scroll to zoom. Double-click to fit."));
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setMinimumSize(200,145);
        auto layout=new QVBoxLayout(&owner);
        layout->setContentsMargins(2,2,2,2);
        layout->setSpacing(3);
        auto row=[&](){
            auto l=new QHBoxLayout;
            l->setSpacing(4);
            layout->addLayout(l);
            return l;
        };
        auto combo=[&](const char* name,QString label){
            auto c=new QComboBox(&owner);
            c->setObjectName(name);
            c->setAccessibleName(label);
            c->setToolTip(label);
            c->setMinimumContentsLength(5);
            c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            c->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            return c;
        };
        auto button=[&](QString text,QString hint){
            auto b=new QToolButton(&owner);
            b->setText(text);
            b->setToolTip(hint);
            return b;
        };
        auto top=row();
        objects=combo("modelSceneBody",tr("Select a CAD object"));
        isolate=button(tr("Isolate"),tr("Show only the selected object"));
        isolate->setObjectName("modelSceneIsolate");
        isolate->setCheckable(true);
        edges=button(tr("Edges"),tr("Show the edges of CAD faces"));
        edges->setObjectName("modelSceneEdges");
        edges->setCheckable(true);
        edges->setChecked(true);
        top->addWidget(objects,1);
        top->addWidget(isolate);
        top->addWidget(edges);
        fields=combo("modelSceneField",tr("Result field"));
        modes=combo("modelSceneView",tr("Plot type"));
        top->addWidget(fields,5);
        top->addWidget(modes,4);
        wire=button(tr("Mesh"),tr("Show element edges"));
        wire->setCheckable(true);
        auto fit=button(tr("Fit"),tr("Reset the camera"));
        top->addWidget(wire);
        top->addWidget(fit);
        auto selection=row();
        pickLabel=new QLabel(tr("Pick"),&owner);
        selection->addWidget(pickLabel);
        kinds=combo("modelSceneMode",tr("Selection type"));
        kinds->addItem(tr("Domain"),"region");
        kinds->addItem(tr("Boundary"),"boundary");
        kinds->addItem(tr("Edge"),"edge");
        kinds->addItem(tr("Vertex"),"vertex");
        kinds->addItem(tr("Probe"),"probe");
        selection->addWidget(kinds,2);
        level=new QSlider(Qt::Horizontal,&owner);
        level->setObjectName("modelSceneLevel");
        level->setRange(0,1000);
        level->setValue(500);
        level->setAccessibleName(tr("Section or deformation level"));
        levelText=new QLabel(&owner);
        selection->addWidget(level,3);
        selection->addWidget(levelText);
        layout->addWidget(this,1);
        auto controls=row();
        play=button(tr("Play"),tr("Play or pause the transient solution"));
        play->setObjectName("modelScenePlay");
        frames=new QSlider(Qt::Horizontal,&owner);
        frames->setObjectName("modelSceneFrame");
        frames->setAccessibleName(tr("Time step"));
        timeText=new QLabel(&owner);
        controls->addWidget(play);
        controls->addWidget(frames,1);
        controls->addWidget(timeText);
        connect(play,&QToolButton::clicked,this,[this]{
            if(ticker.isActive())stop();
            else {ticker.start(125);play->setText(tr("Pause"));}
        });
        connect(&ticker,&QTimer::timeout,this,[this]{owner.setFrame((owner.frame()+1)%owner.frameCount());});
        connect(frames,&QSlider::valueChanged,this,[this](int i){owner.setFrame(i);});
        connect(fields,&QComboBox::currentIndexChanged,this,[this](int i){owner.setFieldIndex(i);});
        connect(modes,&QComboBox::currentIndexChanged,this,[this]{
            mode=Mode(modes->currentData().toInt());
            picked.reset();
            QSignalBlocker block(level);
            level->setValue(mode==Deformed?620:500);
            refresh();
        });
        connect(level,&QSlider::valueChanged,this,[this]{picked.reset();refresh();});
        connect(kinds,&QComboBox::currentIndexChanged,this,[this]{
            kind=kinds->currentData().toString();
            picked.reset();
            update();
        });
        connect(fit,&QToolButton::clicked,this,[this]{reset();});
        connect(wire,&QToolButton::toggled,this,[this]{update();});
        connect(isolate,&QToolButton::toggled,this,[this]{reset();});
        connect(edges,&QToolButton::toggled,this,[this]{update();});
        connect(objects,&QComboBox::currentIndexChanged,this,[this](int i){
            if(!cad)return;
            selectBody(i>0?std::size_t(i-1):noIndex);
        });
    }

    bool hasBodies() const{return cad && !cad->bodies().empty();}
    std::size_t isolated() const{return isolate->isChecked()?active:noIndex;}
    int dimension() const{return cad?cad->dimension(isolated()):geom?geom->mesh().dimension:0;}
    void selectBody(std::size_t i){
        if(i==noIndex){owner.highlightBody({});return;}
        // A callback may replace the scene or select a different tree node.
        auto name=cad->bodies().at(i).name;
        owner.highlightBody(name);
        if(owner.onBodyPicked)owner.onBodyPicked(name);
    }
    QColor swatch(std::size_t i) const{
        const auto rgb=cad->colour(i);
        return QColor(rgb[0],rgb[1],rgb[2]);
    }
    void showControls(bool model){
        objects->setVisible(model);
        isolate->setVisible(model);
        edges->setVisible(model);
        fields->setVisible(!model);
        modes->setVisible(!model);
        wire->setVisible(!model);
        pickLabel->setVisible(!model);
        kinds->setVisible(!model);
        if(model){
            level->hide();
            levelText->hide();
            play->hide();
            frames->hide();
            timeText->hide();
        }
    }

    const Field* field() const {return current>=0?&results[current]:nullptr;}
    void stop(){ticker.stop();play->setText(tr("Play"));}
    void reset(){
        zoom=1;pan={};
        yaw=dimension()==3?.62:0;
        pitch=yaw?.98:0;
        update();
    }
    void configure(){
        stop();picked.reset();seed.reset();
        showControls(false);
        mode=Surface;
        view={};
        QSignalBlocker blockModes(modes),blockFrames(frames);
        modes->clear();
        modes->addItem(tr("Surface"),Surface);
        modes->addItem(tr("Element quality"),Quality);
        if(geom && geom->mesh().dimension==3){
            modes->addItem(tr("Slice X"),SliceX);
            modes->addItem(tr("Slice Y"),SliceY);
            modes->addItem(tr("Slice Z"),SliceZ);
            if(field())modes->addItem(tr("Isosurface"),Iso);
        }
        if(field() && !field()->vectors.empty()){
            modes->addItem(tr("Arrows"),Arrows);
            if(field()->displacement)modes->addItem(tr("Deformation"),Deformed);
            else{
                modes->addItem(tr("Streamlines"),Streamlines);
                if(owner.frameCount()>1)modes->addItem(tr("Particle paths"),Paths);
            }
        }
        frames->setRange(0,owner.frameCount()-1);
        frames->setValue(0);
        play->setVisible(owner.frameCount()>1);
        frames->setVisible(owner.frameCount()>1);
        timeText->setVisible(owner.frameCount()>1);
        fields->setEnabled(field());
        modes->setEnabled(bool(geom));
        if(field()){
            fieldMin=fieldMax=field()->values[0][0];
            // A fixed colour range makes transient frames comparable.
            for(const auto& row:field()->values)for(double value:row){
                fieldMin=std::min(fieldMin,value);fieldMax=std::max(fieldMax,value);
            }
        }
        wire->setChecked(!field());
        refresh();
    }

    void refresh(){
        bool section=mode>=SliceX && mode<=Iso;
        level->setVisible(section || mode==Deformed);
        levelText->setVisible(section || mode==Deformed);
        tris.clear();curves.clear();update();
        if(!geom)return;
        auto [lo,hi]=geom->bounds();
        auto f=field();
        if(f){
            stats=geom->summary(f->values[view.frame]);
            timeText->setText(tr("t = %1").arg(number(f->times[view.frame])));
        }
        double factor=level->value()/1000.;
        view.cut=section?int(mode)-int(SliceX):-1;
        if(section){
            view.level=mode==Iso?std::lerp(stats.minimum,stats.maximum,factor)
                                :std::lerp(lo[view.cut],hi[view.cut],factor);
            levelText->setText(number(view.level));
        }
        // Logarithmic scale keeps small structural displacements visible.
        view.deformation=mode==Deformed?std::pow(10.,4*factor)-1:0;
        if(mode==Deformed)levelText->setText(number(view.deformation)+"x");
        tris=geom->surface(f,view);
        if(mode==Quality){
            vmin=0;vmax=1;
            for(auto& t:tris)for(auto& a:t.nodes)a.value=geom->quality()[t.cell];
        }else if(f){
            vmin=fieldMin;vmax=fieldMax;
        }
        if(picked && picked->kind=="probe")picked=geom->pick(tris,probeOrigin,probeRay,"probe");
        if(mode==Paths || mode==Streamlines){
            auto trace=[&](Point p){
                auto path=geom->trace(*f,p,view.frame,mode==Paths);
                if(!path.empty())curves.push_back(std::move(path));
            };
            if(seed)trace(*seed);
            else{
                const auto& mesh=geom->mesh();
                std::size_t stride=(mesh.cells.size()+23)/24;
                for(std::size_t i=0;i<mesh.cells.size();i+=stride){
                    Point p{};
                    for(int k=0;k<=mesh.dimension;++k)p=shifted(p,1./(mesh.dimension+1),mesh.points[mesh.cells[i][k]]);
                    trace(p);
                }
            }
        }
    }

    Camera camera(QSize size) const{
        Camera c;
        c.right={std::cos(yaw),std::sin(yaw),0};
        c.up={-std::sin(yaw)*std::cos(pitch),std::cos(yaw)*std::cos(pitch),std::sin(pitch)};
        c.eye={std::sin(yaw)*std::sin(pitch),-std::cos(yaw)*std::sin(pitch),std::cos(pitch)};
        auto [lo,hi]=cad?cad->bounds(isolated()):geom->bounds();
        if(mode==Deformed)for(const auto& tri:tris)for(const auto& v:tri.nodes)for(int i=0;i<3;++i){
            lo[i]=std::min(lo[i],v.point[i]);hi[i]=std::max(hi[i],v.point[i]);
        }
        auto delta=difference(hi,lo);
        c.span=length(delta);
        c.centre=shifted(lo,.5,delta);
        bool bar=field() || mode==Quality;
        int w=std::max(70,size.width()-(bar?96:26)),h=std::max(40,size.height()-84);
        // Fit the projection of the actual vertices. The eight corners
        // of a world-axis box can waste most of the view on slender parts.
        Point low{},high{};
        bool first=true;
        auto include=[&](const Point& pt){
            Point p=difference(pt,c.centre);
            Point uv={inner(p,c.right),inner(p,c.up),0};
            if(first){low=high=uv;first=false;}
            for(int i=0;i<2;++i){low[i]=std::min(low[i],uv[i]);high[i]=std::max(high[i],uv[i]);}
        };
        if(cad){
            for(std::size_t i=0;i<cad->bodies().size();++i)
                if(isolated()==noIndex || isolated()==i)
                    for(const auto& pt:cad->bodies()[i].points)include(pt);
        }else if(mode==Deformed){
            for(const auto& tri:tris)for(const auto& v:tri.nodes)include(v.point);
        }else for(auto pt:geom->mesh().points)include(pt);
        c.centre=shifted(c.centre,(low[0]+high[0])*.5,c.right);
        c.centre=shifted(c.centre,(low[1]+high[1])*.5,c.up);
        c.scale=zoom*.95*std::min(w/std::max(high[0]-low[0],c.span*.01),h/std::max(high[1]-low[1],c.span*.01));
        c.origin=QPointF(w*.5+14+pan.x()*w,h*.5+42+pan.y()*h);
        return c;
    }

    // CAD curves are line segments from the tessellator. Test each
    // fragment against the filled surfaces so rear edges stay hidden.
    void drawEdges(QImage& image,const Camera& c,std::span<const float> depth,int pixelScale) const{
        const int w=image.width(),h=image.height();
        const double radius=.68*pixelScale;
        const double bias=1.5*pixelScale/(c.scale*c.span);
        for(std::size_t i=0;i<cad->bodies().size();++i){
            if(isolated()!=noIndex && i!=active)continue;
            const auto& b=cad->bodies()[i];
            const QRgb ink=i==active?qRgb(147,64,8):qRgb(30,61,86);
            const bool moving=tool && tool->affects(i);
            for(auto e:b.edges){
                Point p=b.points[e[0]],q=b.points[e[1]];
                if(moving){p=mp::gizmo::apply(tool->transform(),p);q=mp::gizmo::apply(tool->transform(),q);}
                const QPointF a=c.project(p),v=c.project(q)-a;
                const double n=std::max(std::abs(v.x()),std::abs(v.y()));
                // Clip in screen space before sampling a very long edge
                // at a high zoom factor.
                double lo=0,hi=1;
                auto clip=[&](double x,double u,double bound){
                    if(std::abs(u)<1e-10)return x>=-radius && x<=bound+radius;
                    double t0=(-radius-x)/u,t1=(bound+radius-x)/u;
                    lo=std::max(lo,std::min(t0,t1));
                    hi=std::min(hi,std::max(t0,t1));
                    return lo<=hi;
                };
                if(!clip(a.x(),v.x(),w) || !clip(a.y(),v.y(),h))continue;
                const double z=inner(difference(p,c.centre),c.eye)/c.span,dz=inner(difference(q,p),c.eye)/c.span;
                const int steps=std::max(1,int(std::ceil(n*(hi-lo)*1.5)));
                for(int j=0;j<=steps;++j){
                    const double t=std::lerp(lo,hi,double(j)/steps);
                    const auto pos=a+t*v;
                    int x0=std::max(0,int(std::floor(pos.x()-radius))),x1=std::min(w-1,int(pos.x()+radius));
                    int y0=std::max(0,int(std::floor(pos.y()-radius))),y1=std::min(h-1,int(pos.y()+radius));
                    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
                        double dx=x+.5-pos.x(),dy=y+.5-pos.y();
                        if(dx*dx+dy*dy<=radius*radius && z+t*dz+bias>=depth[std::size_t(y)*w+x])
                            reinterpret_cast<QRgb*>(image.scanLine(y))[x]=ink;
                    }
                }
            }
        }
    }

    // CAD uses smoothly shaded surface triangles. The mesh and results
    // use the same depth test with the actual P1 field values.
    QImage raster(QSize size,const Camera& c,int pixelScale) const{
        int w=size.width(),h=size.height();
        QImage image(size,QImage::Format_RGB32);
        image.fill(QColor("#f7fafc"));
        std::vector<float> depth(std::size_t(w)*h,-std::numeric_limits<float>::infinity());
        std::array<QRgb,256> lut;
        for(int i=0;i<256;++i)lut[i]=ramp(i/255.).rgb();
        std::vector<unsigned char> mask;
        if(cad && active!=noIndex)mask.resize(depth.size());
        auto fill=[&](const Triangle& tri,QRgb body){
            const auto& v=tri.nodes;
            QPointF a=c.project(v[0].point),b=c.project(v[1].point),e=c.project(v[2].point);
            QPointF u=b-a,t=e-a;
            double det=u.x()*t.y()-u.y()*t.x();
            if(std::abs(det)<1e-9)return;
            int x0=std::max(0,int(std::floor(std::min({a.x(),b.x(),e.x()}))));
            int x1=std::min(w-1,int(std::ceil(std::max({a.x(),b.x(),e.x()}))));
            int y0=std::max(0,int(std::floor(std::min({a.y(),b.y(),e.y()}))));
            int y1=std::min(h-1,int(std::ceil(std::max({a.y(),b.y(),e.y()}))));
            if(x0>x1 || y0>y1)return;
            auto z=[&](int k){return inner(difference(v[k].point,c.centre),c.eye)/c.span;};
            double z0=z(0),z1=z(1),z2=z(2);
            double mu=(std::abs(det)/std::max(length(difference(v[0].point,v[1].point))*
                        length(difference(v[0].point,v[2].point))*c.scale*c.scale,1e-30));
            int region=cad?0:geom->mesh().regions[tri.cell];
            QRgb base=cad?body:QColor::fromHsv(180+int(unsigned(region)*23%63),89,int(190+40*mu)).rgb();
            bool selected=!cad && picked && ((picked->kind=="region" && region==picked->tag) ||
                (picked->kind=="boundary" && tri.face!=noIndex &&
                ((picked->tag && geom->mesh().tags[tri.face]==picked->tag) || tri.face==picked->index)));
            double edge0=.65*QLineF(b,e).length()/std::abs(det);
            double edge1=.65*QLineF(a,e).length()/std::abs(det);
            double edge2=.65*QLineF(a,b).length()/std::abs(det);
            bool wireframe=!cad && wire->isChecked(),colored=field() || mode==Quality;
            double inv=vmax>vmin?255/(vmax-vmin):0;
            for(int y=y0;y<=y1;++y){
                auto pixels=reinterpret_cast<QRgb*>(image.scanLine(y));
                for(int x=x0;x<=x1;++x){
                    double dx=x+.5-a.x(),dy=y+.5-a.y();
                    double p=(dx*t.y()-dy*t.x())/det,q=(dy*u.x()-dx*u.y())/det,r=1-p-q;
                    if(std::min({p,q,r})< -1e-9)continue;
                    double d=r*z0+p*z1+q*z2;
                    auto& prior=depth[std::size_t(y)*w+x];
                    if(d<prior)continue;
                    prior=float(d);
                    QRgb color=base;
                    if(cad){
                        if(!mask.empty())mask[std::size_t(y)*w+x]=tri.cell==active;
                        const double shade=r*v[0].value+p*v[1].value+q*v[2].value;
                        const double gloss=std::max(0.,shade-.94)*140.;
                        auto shadeChannel=[&](int channel){return std::min(255,int(shade*channel+gloss));};
                        color=qRgb(shadeChannel(qRed(base)),shadeChannel(qGreen(base)),shadeChannel(qBlue(base)));
                    }else if(colored){
                        double scalar=r*v[0].value+p*v[1].value+q*v[2].value;
                        color=lut[inv?int(std::clamp((scalar-vmin)*inv,0.,255.)):128];
                    }
                    if(selected)color=qRgb((qRed(color)+255)/2,(qGreen(color)+158)/2,qBlue(color)/2);
                    if(wireframe && (r<edge0 || p<edge1 || q<edge2))color=qRgb(41,63,83);
                    pixels[x]=color;
                }
            }
        };
        if(cad){
            for(std::size_t i=0;i<cad->bodies().size();++i){
                if(isolated()!=noIndex && i!=active)continue;
                auto colour=swatch(i);
                const auto& b=cad->bodies()[i];
                const auto& normals=cad->normals(i);
                std::vector<double> light;
                light.reserve(normals.size());
                const bool moving=tool && tool->affects(i);
                std::vector<Point> positions;
                if(moving){
                    positions.reserve(b.points.size());
                    for(auto point:b.points)positions.push_back(mp::gizmo::apply(tool->transform(),point));
                }
                const auto& vertices=moving?positions:b.points;
                mp::gizmo::Transform rotation;
                if(moving && tool->transform().mode==mp::gizmo::Mode::Rotate){
                    rotation=tool->transform();
                    rotation.pivot={};
                }
                for(auto n:normals){
                    if(rotation.angle!=0)n=mp::gizmo::apply(rotation,n);
                    // Double-sided diffuse shading, key light above left.
                    const double z=inner(n,c.eye);
                    const double key=.75*z+.52*inner(n,c.up)-.4*inner(n,c.right);
                    light.push_back(.48+.57*std::max(0.,z<0?-key:key)+.1*std::abs(z));
                }
                for(auto f:b.triangles){
                    Triangle tri;
                    tri.cell=i;
                    for(int k=0;k<3;++k)tri.nodes[k]={vertices[f[k]],light[f[k]]};
                    fill(tri,colour.rgb());
                }
            }
            if(edges->isChecked())drawEdges(image,c,depth,pixelScale);
            // An amber silhouette leaves the material swatch visible. Use
            // only the winning fragments so hidden bodies stay hidden.
            if(!mask.empty()){
                const int r=2*pixelScale;
                for(int y=0;y<h;++y){
                    auto pixels=reinterpret_cast<QRgb*>(image.scanLine(y));
                    for(int x=0;x<w;++x){
                        auto k=std::size_t(y)*w+x;
                        if(!mask[k])continue;
                        if(x<r || y<r || x+r>=w || y+r>=h ||
                           !mask[k-r] || !mask[k+r] || !mask[k-r*w] || !mask[k+r*w])
                            pixels[x]=qRgb(240,130,24);
                    }
                }
            }
        }else for(const auto& tri:tris)fill(tri,0);
        return image;
    }

    void draw(QPainter& p,QSize size,int pixelScale=1) const{
        const int w=size.width(),h=size.height();
        const auto ink=QColor("#15324a");
        p.fillRect(QRect({},size),QColor("#f7fafc"));
        p.setPen(ink);
        if(!geom && !hasBodies()){
            auto text=cad?tr("Choose Add → Geometry to create a shape\nor open a model to preview its geometry.")
                         :tr("Build a mesh to inspect the model");
            p.drawText(QRect(QPoint(),size).adjusted(8,0,-8,0),Qt::AlignCenter|Qt::TextWordWrap,text);
            return;
        }
        auto c=camera(size);
        auto pixelCamera=c;
        pixelCamera.scale*=pixelScale;
        pixelCamera.origin*=pixelScale;
        p.setRenderHint(QPainter::SmoothPixmapTransform,bool(cad));
        p.drawImage(QRect(QPoint(),size),raster(size*pixelScale,pixelCamera,pixelScale));
        p.setRenderHint(QPainter::Antialiasing);
        const auto& mesh=owner.mesh();
        if(!cad && tris.empty())p.drawText(QRect({},size),Qt::AlignCenter,tr("No surface at this level"));
        if(mode==Arrows){
            const auto& vectors=field()->vectors[view.frame];
            double maxLength=0;
            for(auto v:vectors)maxLength=std::max(maxLength,length(v));
            p.setPen(QPen(QColor("#0b2440"),1.6));
            if(maxLength>0)for(std::size_t i=0;i<vectors.size();i+=(vectors.size()+159)/160){
                auto a=mesh.points[i];
                drawArrow(p,c.project(a),c.project(shifted(a,32/(c.scale*maxLength),vectors[i])),6);
            }
        }
        for(const auto& line:curves){
            QPolygonF path;
            for(auto pt:line)path<<c.project(pt);
            p.setPen(QPen(ink,3.5));p.drawPolyline(path);
            p.setPen(QPen(Qt::white,1.6));p.drawPolyline(path);
            p.setBrush(QColor("#ffe492"));p.setPen(QPen(ink,1.5));
            p.drawEllipse(path.back(),3.,3.);
            p.setBrush(Qt::NoBrush);
        }
        if(picked){
            p.setPen(QPen(QColor("#fe7634"),3));
            if(picked->kind=="boundary" && mesh.dimension==2){
                for(std::size_t i=0;i<mesh.faces.size();++i)if((picked->tag && mesh.tags[i]==picked->tag) || i==picked->index)
                    p.drawLine(c.project(mesh.points[mesh.faces[i][0]]),c.project(mesh.points[mesh.faces[i][1]]));
            }else if(picked->kind=="edge"){
                p.drawLine(c.project(mesh.points[picked->index/mesh.points.size()]),
                           c.project(mesh.points[picked->index%mesh.points.size()]));
            }
            auto pos=c.project(picked->point);
            p.setBrush(Qt::white);
            p.drawEllipse(pos,4.,4.);
            p.setBrush(Qt::NoBrush);
        }
        p.setPen(ink);
        QFont f=font();f.setPixelSize(12);p.setFont(f);
        if(field() || mode==Quality){
            int left=w-76,top=44,bottom=h-43;
            QLinearGradient g(0,bottom,0,top);
            for(int i=0;i<=4;++i)g.setColorAt(i*.25,ramp(vmin==vmax?.5:i*.25));
            p.fillRect(QRect(left,top,11,bottom-top),g);
            auto ticks=h>=240?4:2;
            for(int i=0;i<=ticks;++i){
                double u=double(i)/ticks;
                if(vmin==vmax && u!=.5)continue;
                auto value=number(std::lerp(vmin,vmax,u));
                p.drawText(QRect(left+15,int(std::lerp(bottom,top,u))-10,60,20),Qt::AlignVCenter,value);
            }
        }
        if(w>=280 && h>=190){
            QPointF origin(38,h-60);
            for(int i=0;i<dimension();++i){
                Point unit{};unit[i]=1;
                auto delta=c.project(shifted(c.centre,20/c.scale,unit))-c.origin;
                if(QLineF({},delta).length()<3)continue;
                p.setPen(QPen(QColor(i==0?"#af4228":i==1?"#177356":"#275ebe"),1.6));
                drawArrow(p,origin,origin+delta,5);
                p.drawText((origin+delta*1.32+QPointF(-3,4)),QString("xyz").mid(i,1));
            }
        }
        p.fillRect(QRect(0,0,w,29),QColor(255,255,255,239));
        p.fillRect(QRect(0,h-27,w,27),QColor(255,255,255,239));
        p.setPen(ink);
        QString caption;
        if(cad){
            caption=tr("%1D geometry").arg(dimension());
            if(active!=noIndex){
                const auto& b=cad->bodies()[active];
                caption+="    "+QString::fromStdString(b.name);
                if(!b.material.empty())caption+="   ·   "+QString::fromStdString(b.material);
            }else if(cad->bodies().size()==1)caption+="    "+objects->itemText(1);
            else caption+="    "+tr("%1 objects").arg(cad->bodies().size());
        }else if(mode==Quality)caption=tr("Element quality");
        else if(field()){
            caption=QString::fromStdString(field()->name);
            if(!field()->unit.empty())caption+=" ["+QString::fromStdString(field()->unit)+"]";
            if(owner.frameCount()>1)caption+="    "+timeText->text();
        }else caption=tr("%1D mesh").arg(mesh.dimension);
        if(view.cut>=0 || mode==Deformed)caption+="    "+modes->currentText()+" = "+levelText->text();
        f.setBold(true);f.setPixelSize(14);p.setFont(f);
        p.drawText(QRect(10,0,w-20,28),Qt::AlignVCenter,p.fontMetrics().elidedText(caption,Qt::ElideRight,w-20));
        f.setBold(false);f.setPixelSize(12);p.setFont(f);
        if (cad && cad->bodies().size()>1 && isolated()==noIndex) {
            // Use spare header width for the colour key. The object list
            // remains available when an assembly has too many materials.
            const auto metrics=p.fontMetrics();
            const int left=26+metrics.horizontalAdvance(caption);
            int end=w-10;
            QStringList shown;
            for (std::size_t j=cad->bodies().size();j>0;--j) {
                const auto label=QString::fromStdString(cad->bodies()[j-1].material);
                if (label.isEmpty() || shown.contains(label)) continue;
                const int width=metrics.horizontalAdvance(label)+18;
                if (end-width<left) break;
                end-=width;
                p.fillRect(QRect(end,9,11,11),swatch(j-1));
                p.drawText(QRect(end+17,0,width-16,28),Qt::AlignVCenter,label);
                end-=15;
                shown.append(label);
            }
        }
        QString status=tr("%1 vertices    %2 cells").arg(mesh.points.size()).arg(mesh.cells.size());
        if(cad){
            auto [lo,hi]=cad->bounds(active);
            status=active!=noIndex?tr("Object size"):tr("Overall size");
            status+="    "+number(hi[0]-lo[0])+" × "+number(hi[1]-lo[1]);
            if(cad->dimension(active)==3)status+=" × "+number(hi[2]-lo[2]);
            if(active!=noIndex && isolated()!=noIndex)status+="    "+tr("Isolated");
            if(tool && tool->editing())status=active==noIndex?tr("Select a body to begin."):tool->instruction();
        }else if(picked){
            auto pt=picked->point;
            status=kinds->currentText()+" ";
            if(picked->kind=="probe")status+=number(picked->value);
            else if(picked->kind=="edge")status+=QString("%1-%2").arg(picked->index/mesh.points.size()+1).arg(picked->index%mesh.points.size()+1);
            else if(picked->kind=="vertex")status+=QString::number(picked->index+1);
            else if(picked->tag)status+=tr("tag %1").arg(picked->tag);
            else status+=tr("#%1").arg(picked->index+1);
            status+="    ("+number(pt[0])+", "+number(pt[1])+(mesh.dimension==3?", "+number(pt[2]):QString())+")";
        }else if(mode==Paths || mode==Streamlines)status=tr("Pick a probe to seed a trajectory");
        else if(field() && mode!=Quality)status=tr("Mean %1    Integral %2").arg(number(stats.mean),number(stats.integral));
        p.drawText(QRect(10,h-27,w-20,27),Qt::AlignVCenter,p.fontMetrics().elidedText(status,Qt::ElideRight,w-20));
    }

    bool interactive() const {
        return tool && tool->editing() && hasBodies() && active!=noIndex;
    }
    std::vector<std::size_t> selectionGroup() const {
        std::vector<std::size_t> members;
        if(active!=noIndex){
            if(owners.empty())members.push_back(active);
            else for(std::size_t i=0;i<owners.size();++i)if(owners[i]==owners.at(active))members.push_back(i);
        }
        return members;
    }
    mp::gizmo::Frame handles(const Camera& c) const {
        auto [lo,hi]=cad->bounds(active);
        for(auto i:selectionGroup()) {
            const auto [a,b]=cad->bounds(i);
            for(int j=0;j<3;++j){lo[j]=std::min(lo[j],a[j]);hi[j]=std::max(hi[j],b[j]);}
        }
        const auto pivot=shifted(lo,.5,difference(hi,lo));
        const auto p=c.project(pivot);
        return {pivot,{p.x(),p.y()},c.right,c.up,c.eye,c.scale,
            std::clamp(.22*std::min(width(),height()-56),43.,100.),dimension()==2};
    }
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);
        // Supersample silhouettes while stationary on a normal-DPI display.
        const int scale=cad && !dragged && qint64(width())*height()<2000000?2:1;
        draw(p,size(),scale);
        if(interactive())tool->draw(p,handles(camera(size())),size(),selectionGroup().size()>1);
    }
    void mousePressEvent(QMouseEvent* e) override{
        if(tool && tool->dragging()){owner.cancelDrag();return;}
        press=last=e->position();
        dragged=false;
        if(e->button()==Qt::LeftButton && interactive()){
            const auto c=camera(size());
            auto hit=cad->pick(c.rayStart(press),shifted({},-1,c.eye),isolated());
            if(tool->begin(handles(c),press,hit && *hit==active,selectionGroup())) {
                setFocus(Qt::MouseFocusReason);
                setCursor(Qt::ClosedHandCursor);
                update();
            }
        }
    }
    void leaveEvent(QEvent*) override{
        if(tool && !tool->dragging()){tool->clearHover();unsetCursor();update();}
    }
    void keyPressEvent(QKeyEvent* e) override {
        if(e->key()==Qt::Key_Escape && owner.cancelDrag()) {e->accept();return;}
        QWidget::keyPressEvent(e);
    }
    void hideEvent(QHideEvent*) override{owner.cancelDrag();}
    void mouseDoubleClickEvent(QMouseEvent*) override{owner.cancelDrag();reset();}
    void wheelEvent(QWheelEvent* e) override{
        if(tool && tool->dragging())return;
        zoom=std::clamp(zoom*std::pow(1.15,e->angleDelta().y()/120.),.1,200.);
        update();e->accept();
    }
    void dragTo(QPointF pos) {
        if(isolated()!=noIndex)tool->move(pos,{});
        else tool->move(pos,cad->bodies());
        update();
    }
    void mouseMoveEvent(QMouseEvent* e) override{
        if(!geom && !hasBodies())return;
        if(!e->buttons()){
            if(interactive() && tool->hover(handles(camera(size())),e->position()))setCursor(Qt::OpenHandCursor);
            else unsetCursor();
            return;
        }
        if(!dragged && (e->position()-press).manhattanLength()<4)return;
        dragged=true;
        if(tool && tool->dragging()){dragTo(e->position());return;}
        auto v=e->position()-last;
        last=e->position();
        if((e->buttons() & Qt::LeftButton) && dimension()==3){
            yaw+=v.x()*.01;
            pitch+=v.y()*.01;
        }else pan+=QPointF(v.x()/std::max(70,width()-((field() || mode==Quality)?96:26)),v.y()/std::max(40,height()-84));
        update();
    }
    void mouseReleaseEvent(QMouseEvent* e) override{
        if(tool && tool->dragging()) {
            if(e->button()==Qt::LeftButton && (dragged || (press-e->position()).manhattanLength()>=4)){
                dragTo(e->position());
                const auto t=tool->transform();
                const auto index=active;
                owner.cancelDrag();
                if(owner.onTransform)owner.onTransform(index,t);
            }else owner.cancelDrag();
            return;
        }
        if(!dragged && hasBodies() && e->button()==Qt::RightButton && owner.onContextMenu){
            const auto c=camera(size());
            const auto hit=cad->pick(c.rayStart(e->position()),shifted({},-1,c.eye),isolated());
            if(hit)owner.onContextMenu(*hit,e->globalPosition().toPoint());
            return;
        }
        if(dragged){dragged=false;update();return;}
        if((!geom && !hasBodies()) || e->button()!=Qt::LeftButton)return;
        auto c=camera(size());
        if(cad){
            auto hit=cad->pick(c.rayStart(e->position()),shifted({},-1,c.eye),isolated());
            if(hit || isolated()==noIndex)selectBody(hit.value_or(noIndex));
            return;
        }
        auto pickAt=[&](QPointF pos){
            return geom->pick(tris,c.rayStart(pos),shifted({},-1,c.eye),kind.toStdString());
        };
        picked=pickAt(e->position());
        if(!picked && (kind=="edge" || kind=="vertex" || kind=="boundary")){
            // A click on a one-pixel silhouette may round just outside
            // the surface. Probe and domain picks remain exact.
            for(auto offset:{QPoint(2,0),QPoint(-2,0),QPoint(0,2),QPoint(0,-2),
                             QPoint(2,2),QPoint(-2,2),QPoint(2,-2),QPoint(-2,-2)}){
                picked=pickAt(e->position()+offset);
                if(picked)break;
            }
        }
        if(picked && kind=="probe"){
            probeOrigin=c.rayStart(e->position());
            probeRay=shifted({},-1,c.eye);
        }
        if(mode==Streamlines || mode==Paths){
            if(!picked)seed.reset();
            else if(kind=="probe")seed=picked->point;
            refresh();
        }
        update();
        if(picked && owner.onPick){
            auto hit=*picked;
            owner.onPick(hit);
        }
    }
};

ModelScene::ModelScene(QWidget* parent):QWidget(parent),d(std::make_unique<Impl>(*this)){
    d->configure();
}
ModelScene::~ModelScene()=default;

void ModelScene::setData(Mesh mesh,std::vector<Field> fields){
    Geometry g(std::move(mesh));
    for(auto& f:fields){
        if(f.times.empty() && std::max(f.values.size(),f.vectors.size())==1)f.times={0};
        if(f.values.empty() && !f.vectors.empty()){
            for(auto& row:f.vectors){
                auto& values=f.values.emplace_back();
                for(auto p:row)values.push_back(length(p));
            }
        }
        g.validate(f);
    }
    d->cad.reset();
    d->active=noIndex;
    d->geom=std::move(g);
    d->results=std::move(fields);
    QSignalBlocker block(d->fields);
    d->fields->clear();
    d->current=d->results.empty()?-1:0;
    if(d->results.empty())d->fields->addItem(tr("Mesh"));
    for(const auto& f:d->results)d->fields->addItem(QString::fromStdString(f.name));
    d->reset();
    d->configure();
}
std::optional<mp::gizmo::Frame> ModelScene::gizmoFrame() const{
    if(!d->hasBodies() || d->active==noIndex)return {};
    return d->handles(d->camera(d->size()));
}
void ModelScene::enableTransforms(){
    if(d->tool)return;
    d->tool=new ModelGizmo(this);
    d->tool->refresh=[this]{d->update();};
    static_cast<QVBoxLayout*>(layout())->insertWidget(1,d->tool);
    d->setMouseTracking(true);
    d->setFocusPolicy(Qt::ClickFocus);
    d->setToolTip(tr("Select a shape and choose Move, Rotate or Scale. Drag the background to orbit, right-drag to pan, right-click to delete."));
}
void ModelScene::setEditingEnabled(bool enabled){
    if(!d->tool)return;
    if(!enabled)cancelDrag();
    d->tool->setEnabled(enabled);
    d->update();
}
bool ModelScene::cancelDrag(){
    if(!d || !d->tool || !d->tool->cancel())return false;
    d->unsetCursor();
    d->dragged=false;
    d->update();
    return true;
}
void ModelScene::setBodies(std::vector<Body> bodies,std::vector<std::size_t> owners){
    if(!owners.empty() && owners.size()!=bodies.size())throw std::invalid_argument("Invalid geometry owner list.");
    cancelDrag();
    // Validate before modifying the current display. A rejected update
    // leaves the last valid scene and its selection untouched.
    BodyScene next(std::move(bodies));
    const auto& old=this->bodies();
    const auto& incoming=next.bodies();
    const auto previous=d->active==noIndex?std::string{}:old.at(d->active).name;
    const auto oldDimension=d->dimension();
    const bool related=!old.empty() && old.size()==incoming.size() &&
        std::equal(old.begin(),old.end(),incoming.begin(),[](const auto& a,const auto& b){return a.name==b.name;});
    const auto previousView=related?d->camera(d->size()):Camera{};
    const bool wasIsolated=d->isolated()!=noIndex;

    d->stop();d->geom.reset();d->results.clear();d->picked.reset();d->seed.reset();
    d->current=-1;d->mode=Surface;d->view={};d->stats={};
    d->tris.clear();d->curves.clear();
    d->cad=std::move(next);
    d->owners=std::move(owners);
    d->showControls(true);
    d->active=noIndex;
    QSignalBlocker blockObjects(d->objects),blockIsolate(d->isolate);
    d->objects->clear();
    d->objects->addItem(tr("All objects"));
    for(std::size_t i=0;i<this->bodies().size();++i){
        const auto& b=this->bodies()[i];
        if(b.name==previous)d->active=i;
        QPixmap swatch(13,13);
        swatch.fill(d->swatch(i));
        auto item=QString::fromStdString(b.name);
        if(!b.material.empty())item+="   ·   "+QString::fromStdString(b.material);
        d->objects->addItem(QIcon(swatch),item,QString::fromStdString(b.name));
    }
    d->objects->setEnabled(d->hasBodies());
    d->objects->setCurrentIndex(d->active==noIndex?0:int(d->active)+1);
    d->isolate->setEnabled(d->active!=noIndex && this->bodies().size()>1);
    d->isolate->setChecked(wasIsolated && d->active!=noIndex && this->bodies().size()>1);
    d->edges->setEnabled(d->hasBodies());
    if(!related || oldDimension!=d->dimension()){
        d->reset();
    }else{
        // Keep the scene in world coordinates during a parameter edit.
        // Re-fitting each time would make a radius change invisible.
        const auto view=d->camera(d->size());
        const double zoom=d->zoom*previousView.scale/view.scale;
        if(zoom<.22 || zoom>std::max(1.32,d->zoom*1.32)){
            d->zoom=1;d->pan={};
        }else{
            d->zoom=std::clamp(zoom,.1,200.);
            auto delta=previousView.project(view.centre)-view.origin;
            d->pan+=QPointF(delta.x()/std::max(70,d->width()-26),delta.y()/std::max(40,d->height()-84));
            if(std::abs(d->pan.x())>.69 || std::abs(d->pan.y())>.69)d->pan={};
        }
        d->update();
    }
}
const std::vector<Body>& ModelScene::bodies() const{
    static const std::vector<Body> empty;
    return d->cad?d->cad->bodies():empty;
}
void ModelScene::highlightBody(const std::string& name){
    if(!d->cad)return;
    const auto& all=bodies();
    const auto pos=std::find_if(all.begin(),all.end(),[&](const Body& body){return name==body.name;});
    const auto index=pos==all.end()?noIndex:std::size_t(pos-all.begin());
    if(index==d->active)return;
    cancelDrag();
    d->unsetCursor();
    const bool isolated=d->isolated()!=noIndex;
    d->active=index;
    QSignalBlocker block(d->objects);
    d->objects->setCurrentIndex(index==noIndex?0:int(index)+1);
    d->isolate->setEnabled(index!=noIndex && all.size()>1);
    if(index==noIndex)d->isolate->setChecked(false);
    if(isolated)d->reset();
    else d->update();
}
void ModelScene::clear(){
    if(d->cad){setBodies({});return;}
    d->geom.reset();
    d->results.clear();
    d->current=-1;
    QSignalBlocker block(d->fields);
    d->fields->clear();
    d->configure();
}
QImage ModelScene::renderFrame(QSize size){
    if(size.width()<100 || size.height()<100 || qint64(size.width())*size.height()>33554432)return {};
    QImage image(size,QImage::Format_RGB32);
    if(image.isNull())return {};
    QPainter p(&image);
    int scale=std::max(1,std::min(size.height()/450,size.width()/600));
    p.scale(scale,scale);
    d->draw(p,QSize((size.width()+scale-1)/scale,(size.height()+scale-1)/scale),scale);
    p.end();
    return image;
}
int ModelScene::frameCount() const{return d->field()?int(d->field()->times.size()):1;}
int ModelScene::frame() const{return int(d->view.frame);}
void ModelScene::pause(){d->stop();}
void ModelScene::setFrame(int i){
    if(i<0 || i>=frameCount() || i==frame())return;
    d->view.frame=std::size_t(i);
    {QSignalBlocker block(d->frames);d->frames->setValue(i);}
    if(d->picked && (d->mode==Deformed || d->mode==Iso))d->picked.reset();
    d->refresh();
    if(onFrameChanged)onFrameChanged();
}
Summary ModelScene::summary() const{return d->field()?d->stats:Summary{};}
int ModelScene::fieldIndex() const{return d->current;}
void ModelScene::setFieldIndex(int i){
    if(i<0 || i>=int(d->results.size()) || i==d->current)return;
    d->current=i;
    {QSignalBlocker block(d->fields);d->fields->setCurrentIndex(i);}
    d->configure();
    if(onFrameChanged)onFrameChanged();
}
const Mesh& ModelScene::mesh() const{
    static const Mesh empty;
    return d->geom?d->geom->mesh():empty;
}
const std::vector<Field>& ModelScene::fields() const{return d->results;}
std::pair<Point,Point> ModelScene::bounds() const{
    if(d->cad)return d->cad->bounds(d->isolated());
    return d->geom?d->geom->bounds():std::pair<Point,Point>{};
}
std::optional<Pick> ModelScene::selection() const{return d->picked;}
void ModelScene::setPickMode(const std::string& kind){
    int i=d->kinds->findData(QString::fromStdString(kind));
    if(i>=0)d->kinds->setCurrentIndex(i);
}
} // namespace penta::ide
