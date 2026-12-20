#include "model_gizmo.hpp"

#include <QButtonGroup>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QToolButton>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace penta::ide {
namespace g=mp::gizmo;
using g::Handle;
namespace {
g::Pixel pixel(QPointF p){return {p.x(),p.y()};}
QPointF pt(g::Pixel p){return {p[0],p[1]};}
QColor tint(Handle h) {
    switch(h) {
        case Handle::X:case Handle::YZ: return QColor("#d33532");
        case Handle::Y:case Handle::ZX: return QColor("#00855b");
        case Handle::Z:case Handle::XY: return QColor("#255edd");
        default: return QColor("#12344d");
    }
}
QString value(double x){return QString::number(x,'g',5);}
}
ModelGizmo::ModelGizmo(QWidget* parent):QWidget(parent) {
    setObjectName("modelTransformBar");
    auto* layout=new QHBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(3);
    tools=new QButtonGroup(this);
    auto tool=[&](int id,const char* name,QString label,QString tip) {
        auto* b=new QToolButton(this);
        b->setText(label);
        b->setObjectName(name);
        b->setToolTip(tip);
        b->setCheckable(true);
        b->setStyleSheet(QStringLiteral("QToolButton {padding: 3px 6px; border: 1px solid #bccad3; border-radius: 3px;} "
            "QToolButton:hover {border-color: #147886;} QToolButton:checked {background: #107584; color:white; border-color:#107584;}"));
        tools->addButton(b,id);
        layout->addWidget(b);
        if(id==0)b->setChecked(true);
    };
    tool(0,"modelSelect",tr("Select"),tr("Pick a body. Drag the background to orbit the camera."));
    tool(1,"modelMove",tr("Move"),tr("Drag an arrow, a plane pad or the centre to translate the selection."));
    tool(2,"modelRotate",tr("Rotate"),tr("Drag a ring to turn the selection about its centre."));
    tool(3,"modelScale",tr("Scale"),tr("Drag a square to scale uniformly about the centre."));
    layout->addSpacing(5);
    layout->addStretch();
    layout->addWidget(new QLabel(tr("Snap"),this));
    snap=new QComboBox(this);
    snap->setObjectName("modelSnap");
    snap->setAccessibleName(tr("Snap mode"));
    snap->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    layout->addWidget(snap);
    grid=new QDoubleSpinBox(this);
    grid->setObjectName("modelGrid");
    grid->setAccessibleName(tr("Grid spacing"));
    grid->setToolTip(tr("Grid spacing in model units"));
    grid->setDecimals(8);
    grid->setRange(1e-8,1e8);
    grid->setValue(.1);
    grid->setSingleStep(.05);
    grid->setFixedWidth(116);
    layout->addWidget(grid);
    auto updateTools=[this]() {
        cancel();
        const bool on=snap->currentIndex()>0;
        const auto prev=snap->currentData().toInt();
        const QSignalBlocker block(snap);
        snap->clear();
        snap->addItem(tr("Off"),0);
        if(mode()==g::Mode::Move) {
            snap->addItem(tr("Grid"),int(g::Snap::Grid));
            snap->addItem(tr("Vertex"),int(g::Snap::Vertex));
            snap->addItem(tr("Edge"),int(g::Snap::Edge));
            snap->addItem(tr("Surface"),int(g::Snap::Surface));
            snap->setToolTip(tr("Snap the centre to the grid or a feature on another visible body."));
        } else {
            snap->addItem(mode()==g::Mode::Rotate?tr("15°"):tr("0.1×"),int(g::Snap::Grid));
            snap->setToolTip(tr("Round the angle or scale factor to this increment."));
        }
        snap->setCurrentIndex(on?std::max(1,snap->findData(prev)):0);
        snap->setEnabled(tools->checkedId()!=0);
        grid->setVisible(editing() && mode()==g::Mode::Move && settings().snap==g::Snap::Grid);
        if(refresh)refresh();
    };
    connect(tools,&QButtonGroup::idClicked,this,updateTools);
    connect(snap,&QComboBox::currentIndexChanged,this,[this] {
        grid->setVisible(editing() && mode()==g::Mode::Move && settings().snap==g::Snap::Grid);
        if(refresh)refresh();
    });
    updateTools();
}
bool ModelGizmo::editing() const {return isEnabled() && tools->checkedId()>0;}
g::Mode ModelGizmo::mode() const {
    return tools->checkedId()==2?g::Mode::Rotate:tools->checkedId()==3?g::Mode::Scale:g::Mode::Move;
}
g::Settings ModelGizmo::settings() const {
    g::Settings s;
    s.snap=g::Snap(snap->currentData().toInt());
    s.grid=grid->value();
    return s;
}
QString ModelGizmo::instruction() const {
    if(!editing())return {};
    if(mode()==g::Mode::Scale)return tr("Drag a square to scale uniformly. Esc cancels.");
    if(mode()==g::Mode::Rotate)return tr("Drag a ring to rotate about X, Y or Z. Esc cancels.");
    if(settings().snap>g::Snap::Grid)return tr("Drag the centre to a feature on another object. Arrows constrain movement.");
    return tr("Drag an axis, plane or centre. Esc cancels.");
}
void ModelGizmo::clearHover() {hot=Handle::None;}
bool ModelGizmo::hover(const g::Frame& f,QPointF p) {
    const auto prev=hot;
    hot=g::pick(f,mode(),pixel(p),8,15);
    if(hot!=prev && refresh)refresh();
    return hot!=Handle::None;
}
bool ModelGizmo::begin(const g::Frame& f,QPointF p,bool onObject,std::vector<std::size_t> selected) {
    if(!editing())return false;
    pressed=g::pick(f,mode(),pixel(p),8,15);
    if(pressed==Handle::None && onObject && mode()==g::Mode::Move)pressed=Handle::Center;
    if(!dragging())return false;
    start=f;
    down=pixel(p);
    group=std::move(selected);
    result={};
    result.transform.mode=mode();
    result.transform.pivot=start.pivot;
    return true;
}
void ModelGizmo::move(QPointF p,std::span<const mp::scene::Body> bodies) {
    result=g::drag(start,mode(),pressed,down,pixel(p),settings(),bodies,group);
}
bool ModelGizmo::affects(std::size_t i) const {
    return dragging() && std::find(group.begin(),group.end(),i)!=group.end();
}
bool ModelGizmo::cancel() {
    const bool active=dragging();
    pressed=hot=Handle::None;
    group.clear();
    result={};
    return active;
}

void ModelGizmo::draw(QPainter& p,const g::Frame& frozen,QSize size,bool grouped) const {
    g::Frame frame=dragging()?start:frozen;
    const auto& t=result.transform;
    if(dragging() && mode()==g::Mode::Move)frame.screen=g::project(start,g::apply(t,start.pivot));
    const QPointF mid=pt(frame.screen);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setClipRect(0,29,size.width(),size.height()-56);
    if(dragging() && mode()==g::Mode::Move){
        p.setPen(QPen(QColor("#34536b"),1.6,Qt::DashLine));
        p.drawLine(pt(start.screen),mid);
    }
    QFont font=p.font();
    font.setPixelSize(11);font.setBold(true);p.setFont(font);
    for(const auto& path:g::paths(frame,mode())) {
        const auto h=path.handle;
        const bool active=h==(dragging()?pressed:hot);
        const auto colour=active?QColor("#ef8700"):tint(h);
        const QColor halo(255,255,255,225);
        QPolygonF poly;
        for(auto v:path.points)poly<<pt(v);
        if(poly.isEmpty())continue;
        p.setBrush(Qt::NoBrush);
        if(poly.size()==4) {
            auto fill=colour;fill.setAlpha(active?195:105);
            p.setPen(QPen(halo,3));p.drawPolygon(poly);
            p.setPen(QPen(colour,1.6));p.setBrush(fill);p.drawPolygon(poly);
        } else if(poly.size()==1) {
            p.setPen(QPen(halo,2));p.setBrush(colour);
            p.drawEllipse(mid,7,7);
        } else {
            p.setPen(QPen(halo,active?7:5,Qt::SolidLine,Qt::RoundCap));p.drawPolyline(poly);
            p.setPen(QPen(colour,active?4:2.7,Qt::SolidLine,Qt::RoundCap));p.drawPolyline(poly);
            if(poly.size()==2) {
                QPointF b=poly.back();
                auto dist=QLineF(mid,b).length();
                if(dist<2)continue;
                const QPointF v=(b-mid)/dist,n(-v.y(),v.x());
                p.setPen(QPen(halo,1.5));p.setBrush(colour);
                if(mode()==g::Mode::Scale)p.drawRect(QRectF(b-QPointF(6,6),QSizeF(12,12)));
                else p.drawPolygon(QPolygonF{b+v*3,b-v*12+n*6,b-v*12-n*6});
                if(mode()==g::Mode::Move) {
                    const QPointF label=b+v*15;
                    p.setPen(Qt::NoPen);
                    p.drawEllipse(label,9,9);
                    p.setPen(Qt::white);
                    p.drawText(QRectF(label-QPointF(9,9),QSizeF(18,18)),Qt::AlignCenter,
                               h==Handle::X?"X":h==Handle::Y?"Y":"Z");
                }
            }
        }
    }
    if(!dragging() && hot==Handle::None && !grouped){ p.restore();return; }
    if(dragging() && result.target) {
        auto target=pt(g::project(start,*result.target));
        p.setPen(QPen(Qt::white,5));p.setBrush(Qt::NoBrush);p.drawEllipse(target,10,10);
        p.setPen(QPen(QColor("#006956"),2));p.drawEllipse(target,10,10);
    }
    QString label;
    if(dragging()) {
        if(mode()==g::Mode::Move)label=tr("Δ   %1,  %2,  %3").arg(value(t.delta[0]),value(t.delta[1]),value(t.delta[2]));
        if(mode()==g::Mode::Scale)label=tr("Scale   %1×").arg(value(t.factor));
        if(mode()==g::Mode::Rotate)label=tr("%1   %2°").arg(pressed==Handle::X?"X":pressed==Handle::Y?"Y":"Z",value(t.angle*180/std::numbers::pi));
        if(result.target)label+="   ·   "+snap->currentText();
    } else if(grouped)label=tr("Whole geometry step");
    if(!label.isEmpty()){
        font.setPixelSize(12);p.setFont(font);
        const int w=std::min(size.width()-12,p.fontMetrics().horizontalAdvance(label)+22);
        const QRect box((size.width()-w)/2,35,w,25);
        p.setPen(Qt::NoPen);p.setBrush(QColor(16,43,63,230));p.drawRoundedRect(box,5,5);
        p.setPen(Qt::white);p.drawText(box,Qt::AlignCenter,label);
    }
    p.restore();
}
} // namespace penta::ide
