// FigurePanel members. The renderer snapshots these actors for both the CPU
// canvas and vector export, so changing view only updates one set of guides.
using GuidePoint = std::array<double,3>;
using GuideLine = std::pair<GuidePoint,GuidePoint>;
using AxisBounds = std::array<std::array<double,2>,3>;
AxisBounds guideBounds{};
std::array<GuidePoint,3> guideOrigins{};
std::optional<std::array<int,4>> guideSides;
vtkSmartPointer<vtkActor> gridGuide, axisGuide;

vtkSmartPointer<vtkActor> createAxisGuide(const std::array<double,3>& color) {
    auto mapper=vtkSmartPointer<vtkPolyDataMapper>::New();
    mapper->ScalarVisibilityOff();
    auto actor=vtkSmartPointer<vtkActor>::New();
    actor->SetMapper(mapper);
    actor->SetPickable(false);
    actor->GetProperty()->SetColor(color[0],color[1],color[2]);
    actor->GetProperty()->LightingOff();
    actor->GetProperty()->SetLineWidth(1);
    renderer->AddActor(actor);
    return actor;
}

static void setGuideGeometry(vtkActor* actor, const std::vector<GuideLine>& segments) {
    vtkNew<vtkPoints> points;
    points->SetDataTypeToDouble();
    vtkNew<vtkCellArray> lines;
    for(const auto& [first,last]:segments) {
        const vtkIdType ids[]{points->InsertNextPoint(first.data()),points->InsertNextPoint(last.data())};
        lines->InsertNextCell(2,ids);
    }
    vtkNew<vtkPolyData> data;
    data->SetPoints(points);
    data->SetLines(lines);
    vtkPolyDataMapper::SafeDownCast(actor->GetMapper())->SetInputData(data);
}

QPointF projectGuidePoint(const GuidePoint& point) const {
    renderer->SetWorldPoint(point[0],point[1],point[2],1);
    renderer->WorldToDisplay();
    const auto* projected=renderer->GetDisplayPoint();
    return {projected[0],projected[1]};
}

GuidePoint guideMidpoint(int axis) const {
    auto midpoint=guideOrigins[axis];
    midpoint[axis]=(guideBounds[axis][0]+guideBounds[axis][1])*0.5;
    return midpoint;
}

QPointF guideOutward(int axis) const {
    auto start=guideOrigins[axis], end=start;
    start[axis]=guideBounds[axis][0];
    end[axis]=guideBounds[axis][1];
    const auto begin=projectGuidePoint(start), finish=projectGuidePoint(end);
    const auto direction=finish-begin;
    const double length=std::hypot(direction.x(),direction.y());
    if(length<1.0) return {};
    const QPointF normal(-direction.y()/length,direction.x()/length);
    const auto radial=(begin+finish)*0.5-projectGuidePoint({});
    return QPointF::dotProduct(normal,radial)<0 ? -normal : normal;
}

void positionAxisGuides() {
    if(!axisGuide) return;
    const int dimensions=state.dimensions;
    std::array<int,4> sides{};
    if(dimensions==3) {
        const auto* toward=renderer->GetActiveCamera()->GetViewPlaneNormal();
        for(int d=0;d<3;++d) sides[d]=plotting::rearGridSide(toward[d])>0 ? 1 : 0;
        const GuidePoint xSide{guideBounds[0][sides[0]],guideBounds[1][1-sides[1]],0};
        const GuidePoint ySide{guideBounds[0][1-sides[0]],guideBounds[1][sides[1]],0};
        sides[3]=projectGuidePoint(xSide).x()>projectGuidePoint(ySide).x();
    }
    if(guideSides==sides) return;
    guideSides=sides;

    std::vector<GuideLine> grid, axes;
    const auto add=[](std::vector<GuideLine>& destination,GuidePoint first,GuidePoint last) {
        if(last<first) std::swap(first,last);
        const GuideLine segment{first,last};
        if(std::ranges::find(destination,segment)==destination.end()) destination.push_back(segment);
    };
    const auto lineAt=[&](std::vector<GuideLine>& destination, int axis, GuidePoint point) {
        auto end=point;
        point[axis]=guideBounds[axis][0];
        end[axis]=guideBounds[axis][1];
        add(destination,point,end);
    };
    for(int axis=0;axis<dimensions;++axis) {
        auto& origin=guideOrigins[axis];
        origin={};
        if(dimensions==2) {
            const int cross=1-axis;
            origin[cross]=guideBounds[cross][0];
            for(int edge=0;edge<2;++edge) {
                auto border=origin;
                border[cross]=guideBounds[cross][edge];
                border[2]=-0.001;
                lineAt(grid,axis,border);
            }
        } else if(axis<2) {
            origin[1-axis]=guideBounds[1-axis][1-sides[1-axis]];
            origin[2]=guideBounds[2][sides[2]];
        } else {
            origin[0]=guideBounds[0][sides[0]^sides[3]];
            origin[1]=guideBounds[1][1-(sides[1]^sides[3])];
        }
        lineAt(axes,axis,origin);
    }

    for(auto& tick:tickLabels) {
        const int axis=tick.axis;
        const double coordinate=tick.point[axis];
        tick.point=guideOrigins[axis];
        tick.point[axis]=coordinate;
        if(dimensions==2) {
            auto mark=tick.point;
            mark[1-axis]-=0.035;
            add(axes,tick.point,mark);
            GuidePoint at{};
            at[axis]=coordinate;
            at[2]=-0.001;
            lineAt(grid,1-axis,at);
        }
    }
    if(dimensions==3) {
        for(int normal=0;normal<3;++normal) {
            for(int along=0;along<3;++along) {
                if(along==normal) continue;
                const int across=3-normal-along;
                GuidePoint at{};
                at[normal]=guideBounds[normal][sides[normal]];
                for(const double edge:guideBounds[across]) {
                    at[across]=edge;
                    lineAt(grid,along,at);
                }
                for(const auto& tick:tickLabels) if(tick.axis==across) {
                    at[across]=tick.point[across];
                    lineAt(grid,along,at);
                }
            }
        }
        for(const auto& tick:tickLabels) {
            const int axis=tick.axis;
            const int cross=axis==0?1:0;
            auto mark=tick.point;
            const double midpoint=(guideBounds[cross][0]+guideBounds[cross][1])*0.5;
            mark[cross]+=tick.point[cross]<midpoint ? -0.035 : 0.035;
            add(axes,tick.point,mark);
        }
    }

    // Shared box edges carry the axis color when labelled.
    std::erase_if(grid,[&](const auto& segment){return std::ranges::find(axes,segment)!=axes.end();});
    setGuideGeometry(gridGuide,grid);
    gridGuide->SetVisibility(state.style.gridVisible);
    setGuideGeometry(axisGuide,axes);
    renderer->ResetCameraClippingRange();
}
