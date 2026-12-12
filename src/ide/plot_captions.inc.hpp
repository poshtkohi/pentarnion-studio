// FigurePanel members shared by canvas interaction and export layout.
enum class CaptionKind : std::size_t { Text, Context };
std::array<std::optional<QPointF>,2> captionPositions;
std::optional<CaptionKind> captionToPlace;
QRectF captionPreview;
bool placingCaptionWithButton=false;

QRectF annotationBox(int kind,double height) const {
    const auto overlay=std::ranges::find_if(overlays,[kind](const auto& item){return item.kind==kind;});
    if(overlay==overlays.end()||!overlay->actor->GetVisibility())return {};
    const double* position=overlay->actor->GetPosition();
    return {{position[0],height-position[1]-overlay->displayed.height()},overlay->displayed};
}

QRectF captionBox(CaptionKind kind,double height) const {
    if(kind==CaptionKind::Text)return annotationBox(4,height);
    return contextCaption&&contextCaption->GetVisibility()?plottedText(contextCaption,height).bounds:QRectF{};
}

QRectF captionTravel(QSizeF size,double ratio) const {
    const int* pixels=window->GetSize();
    const double margin=4*ratio;
    const auto title=annotationBox(0,pixels[1]);
    const double right=std::max(0.,pixels[0]-size.width()-margin);
    const double bottom=std::max(0.,pixels[1]-size.height()-margin);
    const double left=std::min(margin,right);
    const double top=std::min(title.isEmpty()?margin:title.bottom()+margin,bottom);
    return QRectF(QPointF(left,top),QPointF(right,bottom));
}

QRectF captionAtPosition(CaptionKind kind,QRectF box,QPointF position,double ratio) const {
    const auto travel=captionTravel(box.size(),ratio);
    const auto limit=[&](QPointF at) {
        return QPointF(std::clamp(at.x(),travel.left(),travel.right()),
                       std::clamp(at.y(),travel.top(),travel.bottom()));
    };
    box.moveTopLeft(limit(position));
    const QRectF other=captionBox(kind==CaptionKind::Text?CaptionKind::Context:CaptionKind::Text,
        window->GetSize()[1]);
    const std::array<QRectF,2> obstacles{legendLayout.box,other};
    const auto available=[&](QRectF proposed) {
        return std::ranges::none_of(obstacles,[&](QRectF obstacle){return proposed.intersects(obstacle);});
    };
    if(available(box))return box;
    QRectF best=box;
    double distance=std::numeric_limits<double>::infinity();
    for(const auto& obstacle:obstacles) {
        if(obstacle.isEmpty())continue;
        const double gap=4*ratio;
        const std::array<QPointF,4> alternatives{{
            {obstacle.left()-box.width()-gap,box.y()},
            {obstacle.right()+gap,box.y()},
            {box.x(),obstacle.top()-box.height()-gap},
            {box.x(),obstacle.bottom()+gap}
        }};
        for(const auto& alternative:alternatives) {
            const QRectF candidate(limit(alternative),box.size());
            const double score=(candidate.topLeft()-position).manhattanLength();
            if(score<distance&&available(candidate)){best=candidate;distance=score;}
        }
    }
    return best;
}

void placeMovedCaptions(double height,double ratio) {
    for(const auto kind:{CaptionKind::Context,CaptionKind::Text}) {
        const auto& position=captionPositions[static_cast<std::size_t>(kind)];
        if(!position)continue;
        const auto box=captionBox(kind,height);
        if(box.isEmpty())continue;
        const auto travel=captionTravel(box.size(),ratio);
        const QPointF requested(travel.left()+position->x()*travel.width(),
            travel.top()+position->y()*travel.height());
        const auto placed=captionAtPosition(kind,box,requested,ratio);
        if(kind==CaptionKind::Context) {
            const double* previous=contextCaption->GetPosition();
            const QPointF delta=placed.topLeft()-box.topLeft();
            contextCaption->SetDisplayPosition(qRound(previous[0]+delta.x()),qRound(previous[1]-delta.y()));
        } else {
            const auto overlay=std::ranges::find_if(overlays,[](const auto& item){return item.kind==4;});
            overlay->actor->SetPosition(placed.x(),height-placed.bottom());
        }
    }
}

void cancelCaptionPlacement() {
    if(!captionToPlace)return;
    captionToPlace.reset();
    captionPreview={};
    placingCaptionWithButton=false;
    updatePlotCursor();
    canvas->update();
}

void updateCaptionPreview(QPointF logicalPosition) {
    const auto box=captionBox(*captionToPlace,window->GetSize()[1]);
    if(box.isEmpty()){cancelCaptionPlacement();return;}
    const double ratio=canvas->devicePixelRatioF();
    const QPointF center=logicalPosition*ratio-legendCanvasOffset();
    captionPreview=captionAtPosition(*captionToPlace,box,
        center-QPointF(box.width()*.5,box.height()*.5),ratio);
    canvas->update();
}

bool handleCaptionInteraction(QEvent* event) {
    if(legendDragBox)return false;
    const auto type=event->type();
    if(captionToPlace) {
        if(type==QEvent::KeyPress&&static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
            cancelCaptionPlacement();
            return true;
        }
        // A popup can restore focus after the placement action has armed.
        // Cancel on focus or grab loss only once an actual drag has begun.
        const bool interruptedDrag=placingCaptionWithButton&&
            (type==QEvent::FocusOut||type==QEvent::UngrabMouse);
        if(type==QEvent::Hide||interruptedDrag) {
            cancelCaptionPlacement();
            return false;
        }
        if(type==QEvent::MouseMove||type==QEvent::MouseButtonPress||type==QEvent::MouseButtonRelease) {
            const auto* mouse=static_cast<QMouseEvent*>(event);
            if(mouse->button()==Qt::RightButton){cancelCaptionPlacement();return true;}
            if(type==QEvent::MouseButtonPress)placingCaptionWithButton=mouse->button()==Qt::LeftButton;
            updateCaptionPreview(mouse->position());
            if(type==QEvent::MouseButtonRelease&&mouse->button()==Qt::LeftButton&&placingCaptionWithButton&&captionToPlace) {
                const auto travel=captionTravel(captionPreview.size(),canvas->devicePixelRatioF());
                const auto offset=captionPreview.topLeft()-travel.topLeft();
                captionPositions[static_cast<std::size_t>(*captionToPlace)]=QPointF(
                    offset.x()/std::max(1.,travel.width()),offset.y()/std::max(1.,travel.height()));
                cancelCaptionPlacement();
                render();
            }
            return true;
        }
    }
    if(type!=QEvent::ContextMenu&&type!=QEvent::ToolTip&&type!=QEvent::MouseMove&&
       type!=QEvent::MouseButtonPress&&type!=QEvent::MouseButtonDblClick)return false;
    if(type==QEvent::MouseMove&&dragging)return false;
    QPointF logical;
    if(type==QEvent::ContextMenu)logical=static_cast<QContextMenuEvent*>(event)->pos();
    else if(type==QEvent::ToolTip)logical=static_cast<QHelpEvent*>(event)->pos();
    else logical=static_cast<QMouseEvent*>(event)->position();
    const auto point=logical*canvas->devicePixelRatioF()-legendCanvasOffset();
    const auto height=window->GetSize()[1];
    for(const auto kind:{CaptionKind::Text,CaptionKind::Context}) {
        if(!captionBox(kind,height).contains(point))continue;
        if(type==QEvent::ContextMenu) {
            const auto* context=static_cast<QContextMenuEvent*>(event);
            auto* menu=new QMenu(canvas);
            menu->setObjectName(QStringLiteral("plotCaptionContextMenu"));
            QObject::connect(menu,&QMenu::aboutToHide,menu,&QObject::deleteLater);
            auto* move=menu->addAction(QCoreApplication::translate("FigureManager","Move Caption"));
            move->setObjectName(QStringLiteral("moveCaption"));
            auto* reset=menu->addAction(QCoreApplication::translate("FigureManager","Reset Caption Position"));
            reset->setObjectName(QStringLiteral("resetCaptionPosition"));
            reset->setEnabled(captionPositions[static_cast<std::size_t>(kind)].has_value());
            QObject::connect(move,&QAction::triggered,canvas,[this,kind] {
                QTimer::singleShot(0,canvas,[this,kind] {
                    if(!canvas->isVisible()||captionBox(kind,window->GetSize()[1]).isEmpty())return;
                    canvas->setFocus(Qt::MouseFocusReason);
                    captionToPlace=kind;
                    canvas->setCursor(Qt::SizeAllCursor);
                });
            });
            QObject::connect(reset,&QAction::triggered,canvas,[this,kind] {
                captionPositions[static_cast<std::size_t>(kind)].reset();
                render();
            });
            menu->popup(context->globalPos());
        } else if(type==QEvent::ToolTip) {
            const auto* help=static_cast<QHelpEvent*>(event);
            QToolTip::showText(help->globalPos(),
                QCoreApplication::translate("FigureManager","Right-click the caption to move it."),canvas);
        } else if(type==QEvent::MouseMove)canvas->setCursor(Qt::ArrowCursor);
        return true;
    }
    if(type==QEvent::MouseMove&&!legendDragBox)updatePlotCursor();
    return false;
}

void paintCaptionPreview(QPainter& painter) const {
    if(!captionToPlace||captionPreview.isEmpty())return;
    const double ratio=canvas->devicePixelRatioF();
    painter.save();
    painter.scale(1./ratio,1./ratio);
    painter.translate(legendCanvasOffset());
    painter.setPen(QColor(64,114,149));
    painter.setBrush(QColor(255,255,255,240));
    painter.drawRect(captionPreview);
    if(*captionToPlace==CaptionKind::Text)
        painter.drawImage(captionPreview,rasterLabelImages[4]);
    else if(contextCaption) {
        const auto layout=plottedText(contextCaption,window->GetSize()[1]);
        const QFontMetricsF metrics(layout.font);
        painter.setFont(layout.font);
        painter.setPen(QColor(31,31,31));
        for(qsizetype i=0;i<layout.lines.size();++i)
            painter.drawText(captionPreview.topLeft()+QPointF(0,metrics.ascent()+i*metrics.lineSpacing()),layout.lines[i]);
    }
    painter.restore();
}
