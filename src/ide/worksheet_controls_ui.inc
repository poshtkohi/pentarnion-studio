static bool equalSettings(const runtime::UiPanelSnapshot& a, const runtime::UiPanelSnapshot& b) {
    if (a.key!=b.key || a.cell!=b.cell || a.inlinePlacement!=b.inlinePlacement ||
        a.figure!=b.figure || a.appearance!=b.appearance ||
        a.controls.size()!=b.controls.size()) return false;
    for (std::size_t index=0;index<a.controls.size();++index) {
        const auto& x=a.controls[index];
        const auto& y=b.controls[index];
        if (x.key!=y.key || x.label!=y.label || x.binding!=y.binding || x.kind!=y.kind ||
            x.update!=y.update || x.runRole!=y.runRole || x.value!=y.value ||
            x.staged!=y.staged || x.min!=y.min || x.max!=y.max || x.step!=y.step ||
            x.choices.size()!=y.choices.size()) return false;
        for (std::size_t c=0;c<x.choices.size();++c) {
            if (x.choices[c].key!=y.choices[c].key || x.choices[c].label!=y.choices[c].label ||
                x.choices[c].value!=y.choices[c].value) return false;
        }
    }
    return true;
}

void WorksheetEditor::rememberInteractivePanel(const runtime::UiPanelSnapshot& current) {
    if (position(QString::fromStdString(current.cell))<0) return;
    auto existing=std::ranges::find_if(m_model.controls,[&](const auto& panel) {
        return panel.cell==current.cell && panel.key==current.key;
    });
    if (!current.persist) {
        if (existing!=m_model.controls.end()) {
            m_model.controls.erase(existing);
            markStateChanged();
        }
        return;
    }
    auto saved=current;
    saved.id=0;
    saved.document.clear();
    saved.restoreDiagnostic.clear();
    for (auto& item:saved.controls) item.error.clear();
    if (existing!=m_model.controls.end()) {
        if (equalSettings(*existing,saved)) return;
        *existing=std::move(saved);
    } else {
        if (m_model.controls.size()>=24) {
            emit statusMessage(tr("The worksheet can store settings for up to 24 control panels."));
            return;
        }
        m_model.controls.push_back(std::move(saved));
    }
    markStateChanged();
}

void WorksheetEditor::mountInteractivePanel(const QString& cell, const QString& key, QWidget* widget) {
    if (!widget) return;
    removeStoredPanelWidget(cell,key);
    QWidget* host=m_controlHosts.value(cell);
    if (!host) {
        host=new QWidget(m_surface->viewport());
        host->setObjectName(QStringLiteral("worksheetInteractiveControls"));
        auto* layout=new QVBoxLayout(host);
        layout->setContentsMargins(0,0,0,0);
        m_controlHosts.insert(cell,host);
    }
    widget->setProperty("panelKey",key);
    host->layout()->addWidget(widget);
    widget->show();
    queueLayout();
}

void WorksheetEditor::removeStoredPanelWidget(const QString& cell, const QString& key) {
    auto* host=m_controlHosts.value(cell);
    if (!host) return;
    auto* layout=host->layout();
    for (int index=layout->count()-1;index>=0;--index) {
        auto* widget=layout->itemAt(index)->widget();
        if (widget && widget->property("panelKey").toString()==key) {
            delete layout->takeAt(index);
            widget->hide();
            widget->deleteLater();
        }
    }
    queueLayout();
}

void WorksheetEditor::setSavedPanelFactory(SavedPanelFactory factory) {
    m_savedPanelFactory=std::move(factory);
    restoreInteractivePanels();
}

QVector<SourceSnapshot> WorksheetEditor::savedInteractivePrefix(const QString& key) const {
    const auto index=position(key);
    if (index<0) return {};
    const auto& cell=m_model.cells.at(index);
    const auto& history=cell.history;
    if (!history.execution || (history.status!="completed" && history.status!="run individually") ||
        hash(QByteArray::fromStdString(cell.source)).toStdString()!=history.sourceHash) return {};
    return snapshots(0,index);
}

void WorksheetEditor::restoreInteractivePanels() {
    const auto previous=m_controlHosts.keys();
    for (const auto& cell:previous) {
        delete m_controlHosts.take(cell);
        // Retain a prior nonzero height until layout can invalidate the marker.
    }
    for (const auto& panel:m_model.controls) {
        const auto cell=QString::fromStdString(panel.cell);
        if (position(cell)<0) continue;
        auto* widget=m_savedPanelFactory ? m_savedPanelFactory(panel) : nullptr;
        if (!widget) widget=new InteractivePanelWidget(panel,false,{},{},{},m_surface->viewport());
        mountInteractivePanel(cell,QString::fromStdString(panel.key),widget);
    }
    queueLayout();
}

int WorksheetEditor::layoutInteractivePanel(const QString& key, int marker, int width,
                                            int y, int viewportHeight) {
    auto* host=m_controlHosts.value(key);
    const int height=host && host->layout()->count() ? host->layout()->sizeHint().height() : 0;
    if (height!=m_controlsHeights.value(key)) {
        if (height>0) m_controlsHeights.insert(key,height);
        else m_controlsHeights.remove(key);
        m_surface->document()->markContentsDirty(marker,1);
    }
    if (host) {
        host->setGeometry(pageInset,y,width,height);
        host->setVisible(height>0 && y+height>0 && y<viewportHeight);
    }
    return height>0 ? height+resultGap : 0;
}
