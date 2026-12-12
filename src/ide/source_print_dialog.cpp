#include "source_print_dialog.hpp"
#include "source_printing.hpp"
#include "desktop/studio_icons.hpp"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPageSetupDialog>
#include <QPageRanges>
#include <QPrintPreviewWidget>
#include <QPrinter>
#include <QPrinterInfo>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace penta {
namespace {
constexpr auto printWorkspaceStyle = R"(
    QDialog[printWorkspace="true"] { background: #f4f0f6; color: #292235; }
    QFrame#printSettings, QToolBar#sourcePrintToolbar {
        background: #fdfaff; border: 1px solid #d9cfdf; border-radius: 9px;
    }
    QToolBar#sourcePrintToolbar { padding: 4px 7px; spacing: 4px; }
    QToolBar#sourcePrintToolbar::separator { width: 1px; margin: 6px 5px; background: #ddd4e5; }
    QToolBar#sourcePrintToolbar QToolButton {
        background: transparent; border: 1px solid transparent;
        border-radius: 5px; padding: 5px; min-width: 18px; min-height: 18px;
    }
    QToolBar#sourcePrintToolbar QToolButton:hover { background: #ebe3f4; }
    QToolBar#sourcePrintToolbar QToolButton:pressed { background: #ded1eb; }
    QToolBar#sourcePrintToolbar QToolButton:focus { border-color: #79609a; }
    QLabel#printSettingsTitle { color: #443353; font-size: 16px; font-weight: 600; }
    QLabel#sourcePrintPageCount {
        background: #f4eff8; color: #49375a; border-radius: 5px; padding: 5px 8px;
    }
    QLabel#sourcePrintError { color: #a33b4c; }
    QPrintPreviewWidget#sourcePrintPreviewWidget { border: 1px solid #d0c5d9; }
    QFrame#printSettings QComboBox, QFrame#printSettings QLineEdit, QFrame#printSettings QSpinBox {
        background: #ffffff; border: 1px solid #d4c8de; border-radius: 5px; padding: 4px 6px;
    }
    QFrame#printSettings QComboBox:focus, QFrame#printSettings QLineEdit:focus,
    QFrame#printSettings QSpinBox:focus { border-color: #79609a; }
    QFrame#printSettings QLineEdit:disabled { background: #f3eff5; }
    QFrame#printSettings QPushButton {
        background: #f4eff8; color: #463553; border: 1px solid #d4c8de;
        border-radius: 6px; padding: 6px 12px;
    }
    QFrame#printSettings QPushButton:hover { background: #eae1f2; }
    QFrame#printSettings QPushButton:focus { border-color: #79609a; }
    QFrame#printSettings QPushButton#sourcePrintSubmit {
        background: #5b4178; color: #ffffff; border-color: #5b4178;
    }
    QFrame#printSettings QPushButton#sourcePrintSubmit:hover { background: #6a4d8b; }
    QFrame#printSettings QPushButton#sourcePrintSubmit:pressed { background: #493362; }
    QFrame#printSettings QPushButton#sourcePrintSubmit:focus { border-color: #ae93cb; }
)";
}

SourcePrintDialog::SourcePrintDialog(QPrinter& printer,std::unique_ptr<QTextDocument> source,
    std::unique_ptr<QTextDocument> selection,DocumentKind kind,QWidget* parent):QDialog(parent) {
    const bool worksheet=kind==DocumentKind::Worksheet;
    setObjectName(worksheet ? QStringLiteral("worksheetPrintDialog") : QStringLiteral("sourcePrintDialog"));
    setProperty("printWorkspace", true);
    setStyleSheet(QString::fromLatin1(printWorkspaceStyle));
    resize(1180,820);
    const auto title=source->metaInformation(QTextDocument::DocumentTitle);
    setWindowTitle(worksheet ? tr("Print worksheet — %1").arg(title) : tr("Print source — %1").arg(title));
    auto* full=source.release();
    full->setObjectName(worksheet ? QStringLiteral("worksheetPrintSnapshot") : QStringLiteral("sourcePrintSnapshot"));
    full->setParent(this);
    auto* part=selection.release();if(part){part->setObjectName(QStringLiteral("sourcePrintSelection"));part->setParent(this);}
    auto* outer=new QHBoxLayout(this);
    outer->setContentsMargins(14,14,14,14);
    outer->setSpacing(12);
    auto* settingsPanel=new QFrame(this);
    settingsPanel->setObjectName(QStringLiteral("printSettings"));
    auto* settings=new QVBoxLayout(settingsPanel);
    settings->setContentsMargins(16,16,16,14);
    settings->setSpacing(12);
    auto* heading=new QLabel(tr("Print settings"),settingsPanel);
    heading->setObjectName(QStringLiteral("printSettingsTitle"));
    settings->addWidget(heading);
    auto* form=new QFormLayout;
    form->setVerticalSpacing(9);
    auto* destinations=new QComboBox(this);destinations->setObjectName(QStringLiteral("sourcePrintDestination"));destinations->setMinimumWidth(230);
    destinations->addItem(tr("Save as PDF"),QString());
    for(const auto& info:QPrinterInfo::availablePrinters())destinations->addItem(info.printerName(),info.printerName());
    const int current=destinations->findData(printer.printerName());
    if(printer.outputFormat()==QPrinter::NativeFormat&&current>0)destinations->setCurrentIndex(current);
    form->addRow(tr("Destination:"),destinations);
    auto* orientation=new QComboBox(this);orientation->addItems({tr("Portrait"),tr("Landscape")});
    orientation->setCurrentIndex(printer.pageLayout().orientation()==QPageLayout::Landscape?1:0);form->addRow(tr("Orientation:"),orientation);
    auto* range=new QComboBox(this);range->setObjectName(QStringLiteral("sourcePrintRange"));
    range->addItem(tr("All pages"));range->addItem(tr("Pages"));if(part)range->addItem(tr("Selected source"));form->addRow(tr("Print:"),range);
    auto* pages=new QLineEdit(this);pages->setObjectName(QStringLiteral("sourcePrintPages"));pages->setPlaceholderText(tr("e.g. 1-3, 5"));pages->setEnabled(false);form->addRow(tr("Pages:"),pages);
    auto* copies=new QSpinBox(this);copies->setObjectName(QStringLiteral("sourcePrintCopies"));copies->setRange(1,999);copies->setValue(qBound(1,printer.copyCount(),999));form->addRow(tr("Copies:"),copies);
    auto* collate=new QCheckBox(tr("Collate copies"),this);collate->setChecked(printer.collateCopies());form->addRow(collate);
    auto* colour=new QCheckBox(tr("Print in colour"),this);colour->setChecked(printer.colorMode()==QPrinter::Color);form->addRow(colour);
    auto* reverse=new QCheckBox(tr("Last page first"),this);reverse->setChecked(printer.pageOrder()==QPrinter::LastPageFirst);form->addRow(reverse);
    auto* paper=new QPushButton(tr("Paper and margins…"),this);paper->setObjectName(QStringLiteral("sourcePrintPageSetup"));form->addRow(paper);
    settings->addLayout(form);
    auto* error=new QLabel(this);error->setObjectName(QStringLiteral("sourcePrintError"));error->setWordWrap(true);error->setMaximumWidth(260);settings->addWidget(error);settings->addStretch();
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Cancel,this);auto* print=buttons->addButton(tr("Print"),QDialogButtonBox::AcceptRole);
    print->setObjectName(QStringLiteral("sourcePrintSubmit"));settings->addWidget(buttons);outer->addWidget(settingsPanel);
    auto* right=new QVBoxLayout;
    right->setSpacing(8);
    auto* toolbar=new QToolBar(this);
    toolbar->setObjectName(QStringLiteral("sourcePrintToolbar"));
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolbar->setIconSize(QSize(19,19));
    auto* preview=new QPrintPreviewWidget(&printer,this);
    preview->setObjectName(QStringLiteral("sourcePrintPreviewWidget"));
    if (auto* pageView=preview->findChild<QGraphicsView*>()) {
        pageView->setBackgroundBrush(QColor(QStringLiteral("#e3ddea")));
    }
    const auto addTool=[toolbar](const char* name,const char* icon,const QString& label) {
        auto* action=toolbar->addAction(desktop::studioCommandIcon(QString::fromLatin1(icon)),label);
        action->setObjectName(QString::fromLatin1(name));
        action->setToolTip(label);
        if (auto* button=qobject_cast<QToolButton*>(toolbar->widgetForAction(action))) {
            button->setAccessibleName(label);
            button->setFocusPolicy(Qt::StrongFocus);
        }
        return action;
    };
    auto* previous=addTool("printPrevious","Previous",tr("Previous page"));
    auto* count=new QLabel(tr("No pages"),toolbar);
    count->setObjectName(QStringLiteral("sourcePrintPageCount"));
    count->setAlignment(Qt::AlignCenter);
    toolbar->addWidget(count);
    auto* next=addTool("printNext","Next",tr("Next page"));
    const auto updateNavigation=[preview,count,previous,next] {
        const int page=preview->currentPage(),total=preview->pageCount();
        count->setText(total>0 ? tr("Page %1 of %2").arg(page).arg(total) : tr("No pages"));
        previous->setEnabled(page>1 && total>0);
        next->setEnabled(page<total);
    };
    updateNavigation();
    connect(previous,&QAction::triggered,preview,[preview,updateNavigation] {
        preview->setCurrentPage(preview->currentPage()-1);
        updateNavigation();
    });
    connect(next,&QAction::triggered,preview,[preview,updateNavigation] {
        preview->setCurrentPage(preview->currentPage()+1);
        updateNavigation();
    });
    connect(preview,&QPrintPreviewWidget::previewChanged,this,updateNavigation);
    toolbar->addSeparator();
    connect(addTool("printZoomIn","Zoom in",tr("Zoom in")),&QAction::triggered,preview,[preview]{preview->zoomIn();});
    connect(addTool("printZoomOut","Zoom out",tr("Zoom out")),&QAction::triggered,preview,[preview]{preview->zoomOut();});
    toolbar->addSeparator();
    connect(addTool("printFitPage","Fit page",tr("Fit page")),&QAction::triggered,preview,&QPrintPreviewWidget::fitInView);
    connect(addTool("printFitWidth","Fit width",tr("Fit width")),&QAction::triggered,preview,&QPrintPreviewWidget::fitToWidth);
    right->addWidget(toolbar);right->addWidget(preview,1);outer->addLayout(right,1);
    auto document=[full,part,range](){return range->currentIndex()==2&&part?part:full;};
    auto configure=[&printer,destinations,orientation,colour,reverse,copies,collate] {
        if(destinations->currentIndex()==0)printer.setOutputFormat(QPrinter::PdfFormat);
        else {printer.setPrinterName(destinations->currentData().toString());printer.setOutputFormat(QPrinter::NativeFormat);}
        printer.setPageOrientation(orientation->currentIndex()?QPageLayout::Landscape:QPageLayout::Portrait);
        printer.setColorMode(colour->isChecked()?QPrinter::Color:QPrinter::GrayScale);
        printer.setPageOrder(reverse->isChecked()?QPrinter::LastPageFirst:QPrinter::FirstPageFirst);
        printer.setCopyCount(copies->value());printer.setCollateCopies(collate->isChecked());
    };
    connect(preview,&QPrintPreviewWidget::paintRequested,this,[&printer,document,error](QPrinter* target) {
        printer.setPrintRange(QPrinter::AllPages);printer.setPageRanges({});
        // Preview renders each page once, independently of the requested output copies/order.
        const int copiesValue=printer.copyCount();const auto order=printer.pageOrder();printer.setCopyCount(1);printer.setPageOrder(QPrinter::FirstPageFirst);
        QString message;const bool ok=printSourceSnapshot(*document(),*target,&message);error->setText(ok?QString():message);
        printer.setCopyCount(copiesValue);printer.setPageOrder(order);
    });
    auto refresh=[preview]{preview->updatePreview();};
    connect(destinations,&QComboBox::currentIndexChanged,this,[configure,refresh,print,destinations]{configure();print->setText(destinations->currentIndex()?tr("Print"):tr("Save PDF…"));refresh();});
    connect(orientation,&QComboBox::currentIndexChanged,this,[configure,refresh]{configure();refresh();});
    connect(colour,&QCheckBox::toggled,this,[configure,refresh]{configure();refresh();});
    connect(range,&QComboBox::currentIndexChanged,this,[pages,range,refresh]{pages->setEnabled(range->currentIndex()==1);refresh();});
    connect(paper,&QPushButton::clicked,this,[this,&printer,configure,refresh,orientation] {
        configure();QPageSetupDialog dialog(&printer,this);if(dialog.exec()==QDialog::Accepted){orientation->setCurrentIndex(printer.pageLayout().orientation()==QPageLayout::Landscape?1:0);refresh();}
    });
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(print,&QPushButton::clicked,this,[this,&printer,configure,document,range,pages,error,worksheet] {
        configure();printer.setPrintRange(QPrinter::AllPages);printer.setPageRanges({});QString message;
        if(range->currentIndex()==1){const auto requested=QPageRanges::fromString(pages->text());
            const int total=sourcePrintPageCount(*document(),printer,&message);
            if(requested.isEmpty()||requested.lastPage()>total){error->setText(tr("Enter page numbers within 1–%1, for example 1-3, 5.").arg(total));return;}
            printer.setPageRanges(requested);printer.setPrintRange(QPrinter::PageRange);
        }
        if(printer.outputFormat()==QPrinter::PdfFormat){
            const QString title=worksheet ? tr("Save printed worksheet") : tr("Save printed source");
            QString path=QFileDialog::getSaveFileName(this,title,printer.docName()+QStringLiteral(".pdf"),tr("PDF document (*.pdf)"));
            if(path.isEmpty())return;
            if(QFileInfo(path).suffix().isEmpty())path+=QStringLiteral(".pdf");
            // Render to a private sibling-temporary destination, then commit atomically.
            QTemporaryDir temporary;if(!temporary.isValid()){error->setText(tr("Cannot prepare a temporary PDF."));return;}
            const QString original=printer.outputFileName();printer.setOutputFileName(temporary.filePath(QStringLiteral("source.pdf")));
            const bool okay=printSourceSnapshot(*document(),printer,&message);const QString rendered=printer.outputFileName();printer.setOutputFileName(original);
            if(!okay){error->setText(message);return;}QFile input(rendered);QSaveFile output(path);
            if(!input.open(QIODevice::ReadOnly)||!output.open(QIODevice::WriteOnly)){error->setText(tr("Cannot write the selected PDF destination."));return;}
            while(!input.atEnd()){const auto bytes=input.read(65536);if(bytes.isEmpty()&&input.error()!=QFile::NoError){output.cancelWriting();error->setText(input.errorString());return;}
                if(output.write(bytes)!=bytes.size()){output.cancelWriting();error->setText(output.errorString());return;}}
            if(!output.commit()){error->setText(output.errorString());return;}
        }else if(!printSourceSnapshot(*document(),printer,&message)){error->setText(message);return;}
        accept();
    });
    configure();print->setText(destinations->currentIndex()?tr("Print"):tr("Save PDF…"));QTimer::singleShot(0,preview,&QPrintPreviewWidget::updatePreview);
}
}
