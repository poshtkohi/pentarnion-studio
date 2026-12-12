// FigurePanel members shared by the live raster scene and vector export.
struct PlottedText {
    QFont font;
    QStringList lines;
    QRectF bounds;
};

static PlottedText plottedText(vtkTextActor* actor, double canvasHeight) {
    auto* property=actor->GetTextProperty();
    QFont font(QString::fromUtf8(property->GetFontFamilyAsString()));
    font.setPixelSize(std::max(1,property->GetFontSize()));
    font.setBold(property->GetBold());
    font.setItalic(property->GetItalic());
    const QFontMetricsF metrics(font);
    const auto lines=QString::fromUtf8(actor->GetInput()).split(QLatin1Char('\n'));
    double width=0;
    for(const auto& line:lines) width=std::max(width,metrics.horizontalAdvance(line));
    const double height=metrics.lineSpacing()*lines.size();
    const auto* position=actor->GetPosition();
    double x=position[0],y=canvasHeight-position[1];
    if(property->GetJustification()==VTK_TEXT_CENTERED) x-=width*0.5;
    else if(property->GetJustification()==VTK_TEXT_RIGHT) x-=width;
    if(property->GetVerticalJustification()==VTK_TEXT_BOTTOM) y-=height;
    else if(property->GetVerticalJustification()==VTK_TEXT_CENTERED) y-=height*0.5;
    return {std::move(font),lines,{x,y,width,height}};
}

struct ColorScale {
    double low,high;
    bool constant;
    QFont font;
    QRectF bar, bounds;
    double labelX;
    std::vector<std::pair<double,QString>> ticks;
};
std::optional<std::pair<double,double>> meshScalarRange;
std::optional<ColorScale> colorScale;

std::optional<ColorScale> colorScaleAtSize(double width,double height,double ratio) const {
    if(!meshScalarRange||height<42*ratio||width<70*ratio) return {};
    const auto [minimum,maximum]=*meshScalarRange;
    const bool constant=!state.style.colorLimits&&minimum==maximum;
    const double padding=std::max(1.0,std::abs(minimum)*.05);
    const double low=state.style.colorLimits ? state.style.colorLimits->lower :
        constant&&std::isfinite(minimum-padding) ? minimum-padding : minimum;
    const double high=state.style.colorLimits ? state.style.colorLimits->upper :
        constant&&std::isfinite(maximum+padding) ? maximum+padding : maximum;
    const double barWidth=std::clamp(width*.04,8*ratio,26*ratio);
    const double margin=6*ratio,gap=4*ratio,barHeight=height*.46;
    auto font=publicationFont(state.style);
    font.setPixelSize(qRound(std::clamp(width*.045,8*ratio,11*ratio)));
    const QFontMetricsF metrics(font);
    const int count=constant ? 1 : std::clamp(1+static_cast<int>(barHeight/(metrics.height()+3*ratio)),2,5);
    double widest=0;
    std::vector<std::pair<double,QString>> ticks;
    for(int index=0;index<count;++index) {
        const double fraction=constant ? .5 : static_cast<double>(index)/(count-1);
        auto label=QString::number(constant ? minimum : std::lerp(low,high,fraction),'g',4);
        widest=std::max(widest,metrics.horizontalAdvance(label));
        ticks.emplace_back(fraction,std::move(label));
    }
    const double footprint=barWidth+gap+widest;
    if(footprint+2*margin>width*.55) return {};
    const QRectF bar(width-margin-footprint,height*.27,barWidth,barHeight);
    const QRectF bounds(bar.left(),bar.top()-metrics.height()*.5,footprint,bar.height()+metrics.height());
    return ColorScale{low,high,constant,std::move(font),bar,bounds,bar.right()+gap,std::move(ticks)};
}

void dropOverlappingTicks(double width,double height,double ratio) {
    const double gap=2*ratio;
    const QRectF frame(gap,gap,width-2*gap,height-2*gap);
    std::vector<QRectF> occupied;
    occupied.reserve(tickLabels.size()+overlays.size()+2);
    if(colorScale) occupied.push_back(colorScale->bounds.adjusted(-gap,0,gap,0));
    if(contextCaption&&contextCaption->GetVisibility())
        occupied.push_back(plottedText(contextCaption,height).bounds);
    for(const auto& overlay:overlays) {
        if(!overlay.actor->GetVisibility()) continue;
        const auto* position=overlay.actor->GetPosition();
        occupied.emplace_back(position[0],height-position[1]-overlay.displayed.height(),
                              overlay.displayed.width(),overlay.displayed.height());
    }
    for(const auto& tick:tickLabels) {
        if(!tick.actor->GetVisibility()) continue;
        const auto bounds=plottedText(tick.actor,height).bounds;
        const auto clearance=bounds.adjusted(-gap,-gap,gap,gap);
        const bool fits=frame.contains(bounds)&&std::ranges::none_of(occupied,[&](const QRectF& other) {
            return other.intersects(clearance);
        });
        tick.actor->SetVisibility(fits);
        if(fits) occupied.push_back(bounds);
    }
}
