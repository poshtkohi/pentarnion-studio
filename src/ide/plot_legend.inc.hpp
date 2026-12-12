// Members of FigurePanel. The legend uses the same measured layout for the
// raster canvas, mouse hit testing and vector exports.
struct LegendItem {
    QString text;
    QColor color;
    QImage mathImage;
    bool diamond=false;
};
struct LegendLayout {
    QRectF box, movement;
    QFont font, mathFont;
    double padding=0, rowHeight=0, columnWidth=0, sampleWidth=0;
    int columns=1;
    std::vector<LegendItem> items;
};
LegendLayout legendLayout;
std::optional<QPointF> legendPosition;
std::optional<QRectF> legendDragBox;
QPointF legendDragStart, legendDragOffset;

QColor legendLabelColor(const QColor& seriesColor) const {
    return (state.style.legendColumns||state.style.legendPosition||state.style.legendLocation=="eastoutside")&&state.style.legendBox
        ? QColor(35,40,46):seriesColor;
}

double legendHeaderReservation(double width,double height,double plotWidth,double ratio,const QRectF* positionBounds=nullptr) {
    legendLayout={};
    const auto lineCount=state.vectors.size()+state.curves.size();
    const bool meshEntry=state.mesh&&!state.mesh->points.empty()&&state.mesh->scalars.empty()&&
        lineCount<state.style.legendLabels.size()&&!state.style.legendLabels[lineCount].empty();
    const auto count=lineCount+meshEntry;
    if(!state.style.legendVisible||count==0)return 0;
    const auto labelHeight=[&](int kind) {
        const auto overlay=std::ranges::find_if(overlays,[kind](const auto& item){return item.kind==kind;});
        if(overlay==overlays.end())return 0.;
        const auto& size=overlay->size;
        return size.height()*std::min({1.,std::max(1.,width-12*ratio)/size.width(),
            std::max(1.,height*.13)/size.height()});
    };
    // Keep both a manually placed and a default legend out of the title and
    // footer bands. The footer includes the caption and the context line.
    const double top=labelHeight(0)+10*ratio;
    const double footer=labelHeight(4)+24*ratio;
    auto& layout=legendLayout;
    layout.movement=QRectF(8*ratio,top,plotWidth-16*ratio,height-top-footer);
    layout.padding=5*ratio;
    layout.sampleWidth=16*ratio;
    const double points=state.style.legendFontSize.value_or(state.style.fontSize);
    layout.font=publicationFont(state.style);
    layout.font.setPixelSize(std::max(1,qRound(points*96./72.*ratio)));
    layout.mathFont=publicationFont(state.style);
    layout.mathFont.setPointSizeF(std::min(96.,points*ratio));
    const QFontMetricsF metrics(layout.font);
    layout.rowHeight=std::ceil(metrics.height())+4*ratio;
    if(layout.movement.width()<layout.sampleWidth+5*layout.padding||
       layout.movement.height()<layout.rowHeight+2*layout.padding)return 0;

    double widest=0;
    for(std::size_t index=0;index<count;++index) {
        const auto vectorCount=state.vectors.size();
        const auto fallback=index<vectorCount?vectorLabel(state.vectors[index],index).toStdString():
            index==lineCount?state.mesh->label:
            (state.curves[index-vectorCount].label.empty()?"Curve "+std::to_string(index-vectorCount+1):state.curves[index-vectorCount].label);
        const auto source=runtime::plotLegendLabel(state.style,index,fallback);
        const auto raw=QString::fromStdString(source);
        const bool math=raw.size()>2&&raw.startsWith(QLatin1Char('$'))&&raw.endsWith(QLatin1Char('$'));
        const auto text=math?raw:QString::fromStdString(runtime::plotDisplayText(source));
        const auto rgb=runtime::plotColor(state.style,index);
        LegendItem entry{text,QColor::fromRgbF(rgb[0],rgb[1],rgb[2]),{},index==lineCount};
        const double itemWidth=(text==QStringLiteral("$\\ell$")||
            (text.size()==3&&text.front()==QLatin1Char('$')&&text.back()==QLatin1Char('$')))?
            metrics.averageCharWidth()+8*ratio:metrics.horizontalAdvance(text);
        widest=std::max(widest,itemWidth);
        layout.items.push_back(std::move(entry));
    }

    const bool scripted=state.style.legendPosition.has_value();
    const bool eastOutside=!scripted&&state.style.legendLocation=="eastoutside";
    const double widthBudget=positionBounds?std::min(layout.movement.width(),positionBounds->width()):
        eastOutside?std::min(layout.movement.width(),plotWidth*.42):layout.movement.width();
    const double innerWidth=widthBudget-2*layout.padding;
    const double sampleSpace=layout.sampleWidth+2*layout.padding;
    if((eastOutside||positionBounds)&&innerWidth<sampleSpace+12*ratio)return 0;
    const double preferred=std::max(48*ratio,widest+sampleSpace);
    const int columnLimit=std::max(1,static_cast<int>(innerWidth/(sampleSpace+12*ratio)));
    const int columns=state.style.legendColumns?std::min(static_cast<int>(state.style.legendColumns),columnLimit)
                                              :eastOutside?1:std::max(1,static_cast<int>(innerWidth/preferred));
    layout.columns=std::min(static_cast<int>(count),columns);
    layout.columnWidth=std::min(preferred,innerWidth/layout.columns);
    const double maxHeight=positionBounds?std::min(layout.movement.height(),positionBounds->height()):
        eastOutside?layout.movement.height():std::min(layout.movement.height(),
        std::max(height*(state.style.legendColumns?.40:.24),layout.rowHeight+2*layout.padding));
    if(positionBounds&&maxHeight<layout.rowHeight+2*layout.padding)return 0;
    const int maxRows=std::max(1,static_cast<int>((maxHeight-2*layout.padding)/layout.rowHeight));
    const int capacity=maxRows*layout.columns;
    if(static_cast<int>(count)>capacity) {
        layout.items.resize(static_cast<std::size_t>(capacity));
        layout.items.back()={QCoreApplication::translate("FigureManager","+%1 more").arg(count-capacity+1),QColor(60,60,60),{}};
    }
    for(auto& item:layout.items) {
        const auto& text=item.text;
        if(text.size()<=2||!text.startsWith(QLatin1Char('$'))||!text.endsWith(QLatin1Char('$')))continue;
        auto image=renderMathText(text,layout.mathFont,legendLabelColor(item.color),true);
        if(image.isNull())continue;
        const QSize cell(qRound(layout.columnWidth-sampleSpace),qRound(layout.rowHeight));
        if(image.width()>cell.width()||image.height()>cell.height())
            image=image.scaled(cell,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        item.mathImage=std::move(image);
    }
    const int rows=(static_cast<int>(layout.items.size())+layout.columns-1)/layout.columns;
    layout.box=QRectF(QPointF(),QSizeF(layout.columnWidth*layout.columns+2*layout.padding,
        layout.rowHeight*rows+2*layout.padding));
    const auto& location=state.style.legendLocation;
    const bool outside=!scripted&&(location=="auto"||location=="outside");
    return outside?top+layout.box.height()+5*ratio:0;
}

double legendRightReservation(double ratio) const {
    if(!state.style.legendPosition&&state.style.legendLocation=="eastoutside"&&!legendLayout.box.isEmpty())
        return legendLayout.box.width()+12*ratio;
    return 0;
}

void placeLegend(double width,double height,double ratio) {
    auto& layout=legendLayout;
    if(layout.box.isEmpty())return;
    const auto& location=state.style.legendLocation;
    const auto& anchor=state.style.legendPosition;
    const bool west=location=="northwest"||location=="southwest";
    const bool south=location=="southwest"||location=="southeast";
    const bool outside=!anchor&&(location=="auto"||location=="outside");
    const bool eastOutside=!anchor&&location=="eastoutside";
    const auto* viewport=renderer->GetViewport();
    double left=viewport[0]*width,right=viewport[2]*width;
    double top=(1.-viewport[3])*height,bottom=(1.-viewport[1])*height;
    if(!outside&&state.dimensions==2&&(anchor||state.style.legendColumns||eastOutside)&&axisGuide) {
        const auto lower=projectGuidePoint({guideBounds[0][0],guideBounds[1][0],0});
        const auto upper=projectGuidePoint({guideBounds[0][1],guideBounds[1][1],0});
        if(std::isfinite(lower.x())&&std::isfinite(lower.y())&&std::isfinite(upper.x())&&std::isfinite(upper.y())) {
            left=std::clamp(lower.x(),left,right);
            right=std::clamp(upper.x(),left,right);
            top=std::clamp(height-upper.y(),top,bottom);
            bottom=std::clamp(height-lower.y(),top,bottom);
        }
    }
    if(anchor&&(layout.box.width()>right-left||layout.box.height()>bottom-top)){
        const QRectF axes(left,top,right-left,bottom-top);
        legendHeaderReservation(width,height,layout.movement.width()+16*ratio,ratio,&axes);
        if(layout.box.isEmpty())return;
    }
    const double travelX=std::max(0.,layout.movement.width()-layout.box.width());
    const double travelY=std::max(0.,layout.movement.height()-layout.box.height());
    if(legendPosition) {
        layout.box.moveTopLeft(layout.movement.topLeft()+QPointF(travelX*legendPosition->x(),travelY*legendPosition->y()));
        return;
    }
    if(anchor){
        const double x=std::lerp(left,right,(*anchor)[0])-layout.box.width()*.5;
        const double y=std::lerp(bottom,top,(*anchor)[1])-layout.box.height()*.5;
        layout.box.moveTopLeft(QPointF(std::clamp(x,left,std::max(left,right-layout.box.width())),
            std::clamp(y,top,std::max(top,bottom-layout.box.height()))));
        return;
    }
    const double x=eastOutside?right+8*ratio:west?left+6*ratio:right-layout.box.width()-6*ratio;
    const double y=eastOutside?(top+bottom-layout.box.height())*.5:outside?layout.movement.top()
        :south?bottom-layout.box.height()-6*ratio:top+6*ratio;
    layout.box.moveTopLeft(QPointF(std::clamp(x,layout.movement.left(),layout.movement.left()+travelX),
        std::clamp(y,layout.movement.top(),layout.movement.top()+travelY)));
}

void drawLegend(QPainter& painter,const QRectF& box,bool preview=false) const {
    if(box.isEmpty())return;
    const auto& layout=legendLayout;
    painter.save();
    painter.setClipRect(box.adjusted(-1,-1,1,1),Qt::IntersectClip);
    painter.setFont(layout.font);
    if(state.style.legendBox||preview) {
        painter.fillRect(box,QColor(255,255,255,preview?235:250));
        painter.setPen(QPen(preview?QColor(64,114,149):QColor(110,119,127),.75));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(box);
    }
    const QFontMetricsF metrics(layout.font);
    for(std::size_t index=0;index<layout.items.size();++index) {
        const auto& item=layout.items[index];
        const double x=box.left()+layout.padding+(index%layout.columns)*layout.columnWidth;
        const double y=box.top()+layout.padding+(index/layout.columns+.5)*layout.rowHeight;
        if(item.diamond) {
            const double cx=x+layout.sampleWidth*.5;
            const double radius=std::min(layout.sampleWidth,layout.rowHeight)*.32;
            painter.setPen(Qt::NoPen);
            painter.setBrush(item.color);
            painter.drawPolygon(QPolygonF{{cx-radius,y},{cx,y-radius},{cx+radius,y},{cx,y+radius}});
            painter.setPen(item.color);
        } else {
            painter.setPen(QPen(item.color,std::max(1.,layout.padding*.3)));
            painter.drawLine(QPointF(x,y),QPointF(x+layout.sampleWidth,y));
        }
        const auto labelColor=legendLabelColor(item.color);
        painter.setPen(labelColor);
        const double start=x+layout.sampleWidth+layout.padding;
        const double textWidth=layout.columnWidth-layout.sampleWidth-2*layout.padding;
        if(!item.mathImage.isNull()) {
            QSizeF size=item.mathImage.size();
            size.scale(QSizeF(std::min(size.width(),textWidth),std::min(size.height(),layout.rowHeight)),Qt::KeepAspectRatio);
            const QRectF target(QPointF(start,y-size.height()*.5),size);
            if(detachedPaintScene||preview||
               !paintMathText(painter,target,item.text,layout.mathFont,labelColor,true,nullptr))
                painter.drawImage(target,item.mathImage);
        } else {
            painter.drawText(QPointF(start,y+(metrics.ascent()-metrics.descent())*.5),
                metrics.elidedText(item.text,Qt::ElideRight,textWidth));
        }
    }
    painter.restore();
}

QPointF legendCanvasOffset() const {
    const double ratio=canvas->devicePixelRatioF();
    const int* pixels=window->GetSize();
    return {(canvas->width()*ratio-pixels[0])*.5,(canvas->height()*ratio-pixels[1])*.5};
}

bool handleLegendInteraction(QEvent* event) {
    const auto type=event->type();
    if(type==QEvent::FocusOut||type==QEvent::Hide||type==QEvent::UngrabMouse) {
        if(legendDragBox) {
            legendDragBox.reset();
            canvas->update();
        }
        updatePlotCursor();
    } else if(type==QEvent::Leave&&!legendDragBox) {
        updatePlotCursor();
    }
    if(legendLayout.box.isEmpty())return false;
    const double ratio=canvas->devicePixelRatioF();
    if(type==QEvent::ToolTip) {
        const auto* help=static_cast<QHelpEvent*>(event);
        if(!legendLayout.box.contains(QPointF(help->pos())*ratio-legendCanvasOffset()))return false;
        QToolTip::showText(help->globalPos(),QCoreApplication::translate("FigureManager",
            "Drag the legend to move it. Double-click to restore its position."),canvas);
        return true;
    }
    if(type!=QEvent::MouseButtonPress&&type!=QEvent::MouseButtonRelease&&
       type!=QEvent::MouseButtonDblClick&&type!=QEvent::MouseMove)return false;
    const auto* mouse=static_cast<QMouseEvent*>(event);
    const QPointF at=mouse->position()*ratio-legendCanvasOffset();
    const bool overLegend=legendLayout.box.contains(at);
    if(type==QEvent::MouseButtonDblClick&&mouse->button()==Qt::LeftButton&&overLegend) {
        legendDragBox.reset();
        legendPosition.reset();
        render();
        return true;
    }
    if(type==QEvent::MouseButtonPress&&mouse->button()==Qt::LeftButton&&overLegend) {
        legendDragBox=legendLayout.box;
        legendDragStart=mouse->position();
        legendDragOffset=at-legendLayout.box.topLeft();
        canvas->setCursor(Qt::ClosedHandCursor);
        return true;
    }
    if(type==QEvent::MouseMove&&legendDragBox) {
        const auto& movement=legendLayout.movement;
        const QPointF target=at-legendDragOffset;
        legendDragBox->moveTopLeft({std::clamp(target.x(),movement.left(),std::max(movement.left(),movement.right()-legendDragBox->width())),
            std::clamp(target.y(),movement.top(),std::max(movement.top(),movement.bottom()-legendDragBox->height()))});
        canvas->update();
        return true;
    }
    if(type==QEvent::MouseButtonRelease&&mouse->button()==Qt::LeftButton&&legendDragBox) {
        const bool moved=(mouse->position()-legendDragStart).manhattanLength()>=QApplication::startDragDistance();
        if(moved) {
            const auto& movement=legendLayout.movement;
            const auto offset=legendDragBox->topLeft()-movement.topLeft();
            legendPosition=QPointF(offset.x()/std::max(1.,movement.width()-legendDragBox->width()),
                offset.y()/std::max(1.,movement.height()-legendDragBox->height()));
        }
        updatePlotCursor(legendDragBox->contains(at));
        legendDragBox.reset();
        if(moved)render();
        else canvas->update();
        return true;
    }
    if(type==QEvent::MouseMove&&!dragging)updatePlotCursor(overLegend);
    return false;
}

void paintLegendDrag(QPainter& painter) const {
    if(!legendDragBox||(*legendDragBox==legendLayout.box))return;
    const double ratio=canvas->devicePixelRatioF();
    painter.scale(1./ratio,1./ratio);
    painter.translate(legendCanvasOffset());
    drawLegend(painter,*legendDragBox,true);
}
