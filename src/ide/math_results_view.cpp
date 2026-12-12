#include "math_results_view.hpp"
#include "compact_scrollbar.hpp"
#include "editor_font.hpp"
#include "math_text_renderer.hpp"

#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QPainter>
#include <QScrollBar>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QTreeWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace penta {
namespace {
constexpr int eventRole = Qt::UserRole;
constexpr int viewRole = Qt::UserRole + 1;
constexpr int equationRole = Qt::UserRole + 2;

struct EquationBreaks {
    QList<qsizetype> rows, alignment, terms;
};

EquationBreaks equationBreaks(QStringView latex) {
    EquationBreaks breaks;
    int braces=0, environments=0, fences=0, parentheses=0;
    const auto atTop=[&]{return braces==0 && environments==0 && fences==0 && parentheses==0;};
    for(qsizetype i=0;i<latex.size();++i) {
        const auto symbol=latex[i];
        if(symbol==QLatin1Char('\\') && i+1<latex.size()) {
            const auto next=latex[i+1];
            if(!next.isLetter()) {
                if(next==QLatin1Char('\\')&&atTop())breaks.rows.append(i);
                ++i;
                continue;
            }
            qsizetype end=i+2;
            while(end<latex.size()&&latex[end].isLetter())++end;
            const auto command=latex.mid(i+1,end-i-1);
            if(command==u"begin")++environments;
            else if(command==u"end")environments=std::max(0,environments-1);
            else if(command==u"left"||command==u"right") {
                fences=command==u"left"?fences+1:std::max(0,fences-1);
                // A sized delimiter is part of this command, not a second fence.
                while(end<latex.size()&&latex[end].isSpace())++end;
                if(end<latex.size()&&latex[end++]==QLatin1Char('\\')&&end<latex.size()) {
                    if(latex[end].isLetter())while(end<latex.size()&&latex[end].isLetter())++end;
                    else ++end;
                }
            }
            i=end-1;
            continue;
        }
        if(symbol==QLatin1Char('{'))++braces;
        else if(symbol==QLatin1Char('}'))braces=std::max(0,braces-1);
        else if(braces==0 && fences==0 && environments==0) {
            if(symbol==QLatin1Char('(')||symbol==QLatin1Char('['))++parentheses;
            else if(symbol==QLatin1Char(')')||symbol==QLatin1Char(']'))parentheses=std::max(0,parentheses-1);
            else if(atTop()) {
                if(symbol==QLatin1Char('&'))breaks.alignment.append(i);
                if((symbol==QLatin1Char('+')||symbol==QLatin1Char('-'))&&i>0&&i+1<latex.size()&&
                   latex[i-1].isSpace()&&latex[i+1].isSpace())breaks.terms.append(i);
            }
        }
    }
    return breaks;
}

struct EquationRow {
    QString left;
    QString right;
};

QList<EquationRow> alignedRows(const QString& latex) {
    constexpr QStringView begin(u"\\begin{aligned}");
    constexpr QStringView end(u"\\end{aligned}");
    const QStringView formula(latex);
    if(!formula.startsWith(begin)||!formula.endsWith(end))return {};
    const auto body=formula.mid(begin.size(),formula.size()-begin.size()-end.size());
    auto rows=equationBreaks(body).rows;
    rows.append(body.size());
    QList<EquationRow> lines;
    qsizetype start=0;
    for(const auto row:rows) {
        const auto line=body.mid(start,row-start).trimmed();
        start=row+2;
        if(line.isEmpty())continue;
        const auto alignment=equationBreaks(line).alignment;
        if(alignment.size()!=1)return {};
        const auto separator=alignment.front();
        lines.append({line.left(separator).trimmed().toString(),line.mid(separator+1).trimmed().toString()});
    }
    return lines;
}

QStringList equations(const QString& latex) {
    QStringList lines;
    for(const auto& row:alignedRows(latex))
        lines.append(row.left+QLatin1Char(' ')+row.right);
    return lines;
}

QString equationArray(const QList<EquationRow>& rows,bool aligned) {
    if(rows.isEmpty())return {};
    QString markup=aligned?QStringLiteral("\\begin{array}{rl}"):QStringLiteral("\\begin{array}{l}");
    for(qsizetype index=0;index<rows.size();++index) {
        if(index)markup+=QStringLiteral("\\\\");
        const auto& row=rows[index];
        if(aligned)markup+=row.left+QStringLiteral(" & ");
        markup+=row.right;
    }
    return markup+QStringLiteral("\\end{array}");
}

// A JKQT bmatrix otherwise uses left-aligned columns. Render the same entries
// as an explicitly centred array with scalable square brackets.
QString centeredMatrices(QString latex) {
    if(latex.size()>4096)return latex;
    static const QRegularExpression environment(QStringLiteral(R"(\\(begin|end)\{bmatrix\})"));
    struct Replacement { qsizetype start,length; QString text; };
    QList<QRegularExpressionMatch> opens;
    QList<Replacement> replacements;
    auto matches=environment.globalMatch(latex);
    while(matches.hasNext()) {
        const auto match=matches.next();
        if(match.capturedView(1)==u"begin") {
            opens.append(match);
        } else if(!opens.isEmpty()) {
            const auto open=opens.takeLast();
            const QStringView body=QStringView(latex).mid(open.capturedEnd(),match.capturedStart()-open.capturedEnd());
            const auto separators=equationBreaks(body);
            const auto firstRowEnd=separators.rows.isEmpty()?body.size():separators.rows.front();
            const auto columns=std::lower_bound(separators.alignment.cbegin(),separators.alignment.cend(),firstRowEnd)
                -separators.alignment.cbegin()+1;
            replacements.append({open.capturedStart(),open.capturedLength(),
                QStringLiteral("\\left[\\begin{array}{")+QString(columns,QLatin1Char('c'))+QLatin1Char('}')});
            replacements.append({match.capturedStart(),match.capturedLength(),QStringLiteral("\\end{array}\\right]")});
        }
    }
    if(!opens.isEmpty())return latex;
    std::sort(replacements.begin(),replacements.end(),[](const Replacement& a,const Replacement& b) {
        return a.start>b.start;
    });
    for(const auto& replacement:replacements)latex.replace(replacement.start,replacement.length,replacement.text);
    return latex;
}

QString worksheetMarkup(const QString& latex) {
    auto markup=centeredMatrices(latex);
    // The symbolic formatter emits binary signs between spaces. JKQT supplies
    // operator spacing around those. A leading minus is a tight unary glyph.
    static const QRegularExpression unaryMinus(QStringLiteral(R"((^|[{(\[=,&<>|]|\\\\)\s*-(?=\S))"));
    markup.replace(unaryMinus,QStringLiteral("\\1\u2212"));
    return markup;
}


// Keep a full-size native render when possible. Wide systems and sums can
// reflow at top-level math boundaries without breaking matrices or fractions.
class InlineMathLabel final : public QLabel {
public:
    InlineMathLabel(QString plain, const QString& latex, QWidget* parent)
        : QLabel(parent), m_plain(std::move(plain)), m_latex(latex), m_rows(alignedRows(latex)) {
        setTextFormat(Qt::PlainText);
        setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);
        setAlignment(Qt::AlignHCenter|Qt::AlignTop);
        setWordWrap(true);
        setAccessibleDescription(m_plain);
        QSizePolicy sizing(QSizePolicy::Ignored,QSizePolicy::Preferred);
        sizing.setHeightForWidth(true);
        setSizePolicy(sizing);
        if(!latex.isEmpty())m_formula=renderFormula(m_rows.isEmpty()?latex:equationArray(m_rows,true));
        updateRepresentation(m_formula.width());
    }

    QSize minimumSizeHint() const override { return {0,fontMetrics().height()}; }
    QSize sizeHint() const override {
        return {160,m_formula.isNull()?heightForWidth(160):m_formula.height()};
    }
    int heightForWidth(int width) const override {
        const auto pixmap=atWidth(width);
        if(!pixmap.isNull())return pixmap.height();
        if(!m_formula.isNull())return m_formula.height()+compactScrollBarExtent;
        return fontMetrics().boundingRect(QRect(0,0,std::max(1,width),1000000),
            Qt::TextWordWrap|Qt::TextWrapAnywhere|Qt::AlignHCenter,m_plain).height()+2;
    }

protected:
    void changeEvent(QEvent* event) override {
        QLabel::changeEvent(event);
        if (event->type() != QEvent::FontChange || m_fontUpdatePending || m_latex.isEmpty()) return;
        m_fontUpdatePending = true;
        QTimer::singleShot(0, this, [this] {
            m_fontUpdatePending = false;
            m_wrapped.clear();
            m_formula = renderFormula(m_rows.isEmpty() ? m_latex : equationArray(m_rows, true));
            updateRepresentation(width());
            updateGeometry();
        });
    }

    void resizeEvent(QResizeEvent* event) override {
        QLabel::resizeEvent(event);
        updateRepresentation(event->size().width());
    }

    void paintEvent(QPaintEvent* event) override {
        if(!m_scroll || m_scroll->isHidden()) {
            QLabel::paintEvent(event);
            return;
        }
        QPainter painter(this);
        const auto area=contentsRect();
        painter.setClipRect(QRect(area.topLeft(),QSize(area.width(),area.height()-m_scroll->height())));
        painter.drawPixmap(area.topLeft()-QPoint(m_scroll->value(),0),m_formula);
    }

private:
    void updateScroll(bool overflow,int width) {
        if(!overflow) {
            if(m_scroll)m_scroll->hide();
            return;
        }
        if(!m_scroll) {
            m_scroll=new QScrollBar(Qt::Horizontal,this);
            setCompactScrollBar(*m_scroll);
            m_scroll->setObjectName(QStringLiteral("worksheetEquationScroll"));
            m_scroll->setAccessibleName(tr("Scroll mathematical result horizontally"));
            m_scroll->setFocusPolicy(Qt::StrongFocus);
            connect(m_scroll,&QScrollBar::valueChanged,this,[this]{update();});
        }
        m_scroll->setRange(0,std::max(0,m_formula.width()-width));
        m_scroll->setPageStep(width);
        const int extent=compactScrollBarExtent;
        m_scroll->setGeometry(0,height()-extent,width,extent);
        m_scroll->show();
    }

    QPixmap renderFormula(const QString& latex) const {
        auto equationFont = font();
        equationFont.setPointSizeF(editorPointSize(equationFont) + 2.0);
        return QPixmap::fromImage(renderWorksheetEquation(worksheetMarkup(latex), equationFont, palette().color(QPalette::Text)));
    }

    QPixmap wrappedFormula(int width) const {
        int remainingRenders=64;
        const auto render=[&](const QString& formula) {
            if(remainingRenders<=0)return QPixmap();
            --remainingRenders;
            return renderFormula(formula);
        };
        const bool aligned=!m_rows.isEmpty();
        auto sourceRows=m_rows;
        if(!aligned)sourceRows.append(EquationRow{{},m_latex});
        if(sourceRows.size()>48)return {};

        // Measure the left column and the actual array gutters. Every equation
        // and continuation retains the same right-hand-side starting point.
        auto measureRows=sourceRows;
        for(auto& row:measureRows)row.right=QStringLiteral("0");
        const auto columns=render(equationArray(measureRows,aligned));
        const auto zero=render(QStringLiteral("0"));
        if(columns.isNull()||zero.isNull())return {};
        const int available=width-(columns.width()-zero.width())-2;
        if(available<50)return {};

        QList<EquationRow> rows;
        for(const auto& row:sourceRows) {
            const auto whole=render(row.right);
            if(!whole.isNull()&&whole.width()<=available) {
                rows.append(row);
                continue;
            }
            auto cuts=equationBreaks(row.right).terms;
            if(cuts.isEmpty()||cuts.size()>64)return {};
            cuts.prepend(0);
            cuts.append(row.right.size());
            qsizetype first=0;
            while(first+1<cuts.size()) {
                QString best;
                auto last=first+1;
                while(last<cuts.size()) {
                    auto piece=row.right.mid(cuts[first],cuts[last]-cuts[first]).trimmed();
                    if(first!=0)piece.prepend(QStringLiteral("\\quad "));
                    const auto image=render(piece);
                    if(image.isNull()||image.width()>available)break;
                    best=std::move(piece);
                    ++last;
                }
                if(best.isEmpty())return {};
                rows.append({first==0?row.left:QString(),std::move(best)});
                first=last-1;
            }
        }
        const auto composed=render(equationArray(rows,aligned));
        return composed.width()<=width?composed:QPixmap();
    }


    QPixmap atWidth(int width) const {
        if(!m_formula.isNull()&&m_formula.width()<=width)return m_formula;
        if(width<128||m_latex.isEmpty())return {};
        if(m_rows.isEmpty() && m_latex.trimmed().startsWith(QStringLiteral("\\begin{bmatrix}")))
            return {};
        // Layout negotiation can probe several near-identical widths. The
        // floor keeps cached images within the requested width.
        const int key=(width/16)*16;
        if(const auto found=m_wrapped.constFind(key);found!=m_wrapped.cend())return *found;
        if(m_wrapped.size()>=4)m_wrapped.clear();
        const auto wrapped=wrappedFormula(key);
        m_wrapped.insert(key,wrapped);
        return wrapped;
    }

    void updateRepresentation(int width) {
        auto image=atWidth(width);
        const bool overflow=image.isNull()&&!m_formula.isNull();
        updateScroll(overflow,width);
        if(overflow)image=m_formula;
        const auto key=image.isNull()?qint64(0):image.cacheKey();
        if(m_initialized&&m_displayedKey==key)return;
        m_initialized=true;
        m_displayedKey=key;
        setProperty("typeset",!image.isNull());
        if(image.isNull())setText(m_plain);
        else setPixmap(image);
    }

    QString m_plain;
    QString m_latex;
    QList<EquationRow> m_rows;
    QPixmap m_formula;
    QScrollBar* m_scroll=nullptr;
    mutable QHash<int,QPixmap> m_wrapped;
    qint64 m_displayedKey=0;
    bool m_initialized=false;
    bool m_fontUpdatePending=false;
};
}

QImage renderMathematicalResult(const QString& latex, const QFont& font, const QColor& color) {
    if (latex.size() > 12288) return {};
    const auto rows = alignedRows(latex);
    return renderWorksheetEquation(worksheetMarkup(rows.isEmpty() ? latex : equationArray(rows, true)), font, color);
}

MathResultsView::MathResultsView(QWidget* parent, bool inlinePresentation)
    : QWidget(parent),m_more(new QPushButton(tr("Show More Results"),this)) {
    setObjectName(QStringLiteral("mathematicalResults"));
    auto* layout=new QVBoxLayout(this);
    connect(m_more,&QPushButton::clicked,this,&MathResultsView::showNextPage);
    m_more->hide();
    if(inlinePresentation) {
        m_inlineLayout=layout;
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(6);
        layout->addWidget(m_more,0,Qt::AlignHCenter);
        QSizePolicy sizing(QSizePolicy::Expanding,QSizePolicy::Preferred);
        sizing.setHeightForWidth(true);
        setSizePolicy(sizing);
        return;
    }

    m_list=new QTreeWidget(this);
    m_math=new QLabel(this);
    m_plain=new QPlainTextEdit(this);
    layout->setContentsMargins(3, 3, 3, 3);
    auto* splitter = new QSplitter(this);
    layout->addWidget(splitter, 1);
    m_list->setHeaderHidden(true);
    m_list->setMinimumWidth(125);
    splitter->addWidget(m_list);
    auto* view = new QWidget(splitter);
    auto* details = new QVBoxLayout(view);
    details->setContentsMargins(0, 0, 0, 0);
    auto* scroller = new QScrollArea(view);
    m_math->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_math->setIndent(6);
    scroller->setWidget(m_math);
    scroller->setWidgetResizable(true);
    scroller->setMinimumHeight(44);
    details->addWidget(scroller, 1);
    m_plain->setReadOnly(true);
    m_plain->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    details->addWidget(m_plain, 2);
    splitter->addWidget(view);
    splitter->setStretchFactor(1, 1);

    auto* bar = new QHBoxLayout;
    layout->addLayout(bar);
    const QStringList actions{tr("Copy LaTeX"), tr("Copy Studio Source"), tr("Copy Text"), tr("Go to Source")};
    for (int i = 0; i < actions.size(); ++i) {
        auto* button = new QPushButton(actions.at(i), this);
        bar->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, i] {
            if (i < 3) copy(i);
            else if (const auto* item = entry(m_list->currentItem()); item && item->navigate)
                item->navigate(item->event.span);
        });
    }
    bar->addStretch();
    bar->addWidget(m_more);
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this] { showSelection(); });
}

MathResultsView::~MathResultsView() {
    if(m_list)disconnect(m_list,nullptr,this,nullptr);
}

int MathResultsView::heightForWidth(int width) const {
    return m_inlineLayout?m_inlineLayout->totalHeightForWidth(width):QWidget::heightForWidth(width);
}

void MathResultsView::append(const std::vector<runtime::OutputEvent>& outputs,
                             std::function<void(language::SourceSpan)> navigate) {
    const bool nothingVisible = m_visible == 0;
    m_entries.reserve(m_entries.size() + outputs.size());
    for (const auto& output : outputs) m_entries.push_back({output, navigate});
    if (nothingVisible) showNextPage();
    else m_more->setVisible(m_visible < m_entries.size());
}

void MathResultsView::showNextPage() {
    const std::size_t pageSize=m_inlineLayout?24:64;
    const auto end = std::min(m_visible + pageSize, m_entries.size());
    if(m_inlineLayout) {
        for(;m_visible<end;++m_visible)addInlineResult(m_visible);
        m_more->setVisible(m_visible<m_entries.size());
        updateGeometry();
        return;
    }
    for (; m_visible < end; ++m_visible) {
        const auto& output = m_entries.at(m_visible).event;
        const int index = static_cast<int>(m_visible);
        auto* root = new QTreeWidgetItem(m_list);
        const bool math = output.kind == runtime::OutputEvent::Kind::Mathematics;
        root->setText(0, !output.label.empty() ? QString::fromStdString(output.label)
                                             : math ? tr("Mathematical result") : QString::fromStdString(output.text).left(72));
        root->setData(0, eventRole, index);
        root->setData(0, viewRole, -1);
        root->setData(0, equationRole, -1);
        auto addEquations = [&](QTreeWidgetItem* parent, int view, const std::string& latex) {
            const auto rows = equations(QString::fromStdString(latex));
            for (int j = 0; j < rows.size(); ++j) {
                auto* sub = new QTreeWidgetItem(parent);
                sub->setText(0, tr("Equation %1").arg(j + 1));
                sub->setData(0, eventRole, index);
                sub->setData(0, viewRole, view);
                sub->setData(0, equationRole, j);
            }
        };
        addEquations(root, -1, output.latex);
        for (int i = 0; i < static_cast<int>(output.views.size()); ++i) {
            auto* view = new QTreeWidgetItem(root);
            view->setText(0, QString::fromStdString(output.views[i].title));
            view->setData(0, eventRole, index);
            view->setData(0, viewRole, i);
            view->setData(0, equationRole, -1);
            addEquations(view, i, output.views[i].latex);
        }
        if (!m_list->currentItem()) m_list->setCurrentItem(root);
    }
    m_more->setVisible(m_visible < m_entries.size());
}

void MathResultsView::addInlineResult(std::size_t index) {
    const auto& output=m_entries.at(index).event;
    auto* result=new QWidget(this);
    result->setObjectName(QStringLiteral("worksheetInlineResult"));
    auto* layout=new QVBoxLayout(result);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(4);
    m_inlineLayout->insertWidget(m_inlineLayout->count()-1,result);

    const auto addLabel=[&](const QString& title,int detail) {
        auto* label=new QLabel(title,result);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
        if(output.kind==runtime::OutputEvent::Kind::Mathematics)
            label->setAlignment(Qt::AlignHCenter);
        auto emphasis=label->font();
        emphasis.setBold(true);
        label->setFont(emphasis);
        layout->addWidget(label);
        setInlineActions(label,result,index,detail);
    };
    const auto addBody=[&](QString text,const QString& latex,int detail) {
        QLabel* body;
        if(!latex.isEmpty()) {
            body=new InlineMathLabel(std::move(text),latex,result);
            body->setObjectName(QStringLiteral("worksheetInlineFormula"));
        } else {
            body=new QLabel(text,result);
            body->setWordWrap(true);
            body->setTextFormat(Qt::PlainText);
            body->setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);
            if(output.label.empty()&&!text.contains(QLatin1Char('\n')))
                body->setAlignment(Qt::AlignHCenter);
        }
        layout->addWidget(body);
        setInlineActions(body,result,index,detail);
    };

    if(!output.label.empty())addLabel(QString::fromStdString(output.label),-1);
    auto plain=QString::fromStdString(output.text);
    // The transcript includes domain conditions for copying and CLI output.
    // On the page their own formula block displays them immediately below.
    for(const auto& detail:output.views) {
        const auto suffix=QStringLiteral("\n")+QString::fromStdString(detail.title)+QStringLiteral(":\n")+QString::fromStdString(detail.text);
        if(plain.endsWith(suffix))plain.chop(suffix.size());
    }
    if(!plain.isEmpty()||!output.latex.empty())addBody(plain,QString::fromStdString(output.latex),-1);
    if(output.numericApproximationShown&&!output.numericApproximation.empty())
        addInlineApproximation(result,output);
    for(int view=0;view<static_cast<int>(output.views.size());++view) {
        const auto& detail=output.views.at(static_cast<std::size_t>(view));
        addLabel(QString::fromStdString(detail.title),view);
        addBody(QString::fromStdString(detail.text),QString::fromStdString(detail.latex),view);
    }
    setInlineActions(result,result,index);
}

void MathResultsView::addInlineApproximation(QWidget* result,const runtime::OutputEvent& output) {
    const auto text=QString::fromStdString(output.numericApproximation);
    const auto latex=QString::fromStdString(output.numericApproximationLatex);
    auto* row=new InlineMathLabel(QStringLiteral("\u2248 ")+text,
                                  latex.isEmpty()?QString():QStringLiteral("\\approx ")+latex,result);
    row->setObjectName(QStringLiteral("worksheetInlineApproximation"));
    row->setAccessibleName(tr("Numerical approximation"));
    row->setContextMenuPolicy(Qt::ActionsContextMenu);
    row->addAction(tr("Copy Text"),[text]{QApplication::clipboard()->setText(text);});
    if(!latex.isEmpty())row->addAction(tr("Copy LaTeX"),[latex]{QApplication::clipboard()->setText(latex);});
    auto* layout=static_cast<QVBoxLayout*>(result->layout());
    // The label, when present, precedes the exact result body.
    layout->insertWidget(output.label.empty()?1:2,row);
}

void MathResultsView::setExplainResultAction(ExplainResultAction action) {
    m_explainResult=std::move(action);
}

void MathResultsView::setNumericApproximationAction(NumericApproximationAction action) {
    m_numericApproximationAction=std::move(action);
}

void MathResultsView::setInlineActions(QWidget* widget,QWidget* result,std::size_t index,int view) {
    widget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(widget,&QWidget::customContextMenuRequested,this,[this,widget,result,index,view](const QPoint& position) {
        if(index>=m_entries.size())return;
        const auto& entry=m_entries[index];
        const auto& event=entry.event;
        const auto* details=view<0?nullptr:&event.views.at(static_cast<std::size_t>(view));
        const auto text=QString::fromStdString(details?details->text:event.text);
        const auto tex=QString::fromStdString(details?details->latex:event.latex);
        const auto source=QString::fromStdString(details&&!details->source.empty()?details->source:event.source);
        const auto* label=qobject_cast<QLabel*>(widget);
        const auto selection=label?label->selectedText():QString();
        QMenu menu;
        if(view<0&&event.kind==runtime::OutputEvent::Kind::Mathematics&&!event.numericApproximation.empty()) {
            const QPointer<MathResultsView> guard(this);
            const QPointer<QWidget> target(result);
            auto* approximate=menu.addAction(tr("Evaluate Numerically"),[guard,target,index] {
                if(!guard||!target||index>=guard->m_entries.size())return;
                auto& output=guard->m_entries[index].event;
                if(output.numericApproximationShown)return;
                output.numericApproximationShown=true;
                guard->addInlineApproximation(target,output);
                guard->updateGeometry();
                if(guard->m_numericApproximationAction)guard->m_numericApproximationAction(index);
            });
            approximate->setObjectName(QStringLiteral("worksheetEvaluateNumerically"));
            approximate->setEnabled(!event.numericApproximationShown);
        }
        if(m_explainResult&&!tex.isEmpty()) {
            const QPointer<MathResultsView> guard(this);
            const auto span=event.span;
            menu.addAction(tr("Explain this result"),[guard,text,tex,span] {
                if(guard&&guard->m_explainResult)guard->m_explainResult(text,tex,span);
            });
        }
        if(!menu.isEmpty())menu.addSeparator();
        if(!selection.isEmpty())menu.addAction(tr("Copy Selection"),[selection]{QApplication::clipboard()->setText(selection);});
        if(!tex.isEmpty())menu.addAction(tr("Copy LaTeX"),[tex]{QApplication::clipboard()->setText(tex);});
        if(!source.isEmpty())menu.addAction(tr("Copy Studio Source"),[source]{QApplication::clipboard()->setText(source);});
        if(!text.isEmpty())menu.addAction(tr("Copy Text"),[text]{QApplication::clipboard()->setText(text);});
        if(entry.navigate) {
            const auto navigate=entry.navigate;
            const auto span=event.span;
            const QPointer<MathResultsView> guard(this);
            menu.addAction(tr("Go to Source"),[guard,navigate,span]{if(guard)navigate(span);});
        }
        if(!menu.isEmpty())menu.exec(widget->mapToGlobal(position));
    });
}

void MathResultsView::visitOutputs(const std::function<void(const runtime::OutputEvent&)>& visitor) const {
    for (const auto& entry : m_entries) visitor(entry.event);
}

void MathResultsView::clear() {
    if(m_inlineLayout) {
        while(m_inlineLayout->count()>1) {
            auto* item=m_inlineLayout->takeAt(0);
            delete item->widget();
            delete item;
        }
    } else m_list->clear();
    m_entries.clear();
    m_visible=0;
    m_more->hide();
    if(m_inlineLayout)updateGeometry();
    else showSelection();
}

const MathResultsView::Entry* MathResultsView::entry(QTreeWidgetItem* item) const {
    if (!item) return nullptr;
    const auto index = static_cast<std::size_t>(item->data(0, eventRole).toInt());
    return index < m_entries.size() ? &m_entries[index] : nullptr;
}

void MathResultsView::showSelection() {
    auto* selected = m_list->currentItem();
    const auto* current = entry(selected);
    m_math->clear();
    m_math->setMinimumSize(0, 0);
    m_plain->clear();
    if (!current) return;
    const int view = selected->data(0, viewRole).toInt();
    const int equation = selected->data(0, equationRole).toInt();
    QString latex = QString::fromStdString(view < 0 ? current->event.latex : current->event.views[view].latex);
    const QString plain = QString::fromStdString(view < 0 ? current->event.text : current->event.views[view].text);
    if (equation >= 0) latex = equations(latex).value(equation);
    m_plain->setPlainText(plain.isEmpty() ? latex : plain);
    if (latex.isEmpty()) return;
    QString error;
    const auto rows=alignedRows(latex);
    const auto markup=worksheetMarkup(rows.isEmpty()?latex:equationArray(rows,true));
    const auto image = renderWorksheetEquation(markup,font(),palette().color(QPalette::Text),&error);
    if (image.isNull()) {
        m_math->setText(tr("Full result in the text pane. Select a component for an equation preview."));
        m_math->setWordWrap(true);
    } else {
        m_math->setWordWrap(false);
        m_math->setPixmap(QPixmap::fromImage(image));
        m_math->setMinimumSize(image.width() + 12, image.height() + 8);
    }
}

void MathResultsView::copy(int field) const {
    auto* selected = m_list->currentItem();
    const auto* current = entry(selected);
    if (!current) return;
    const int view = selected->data(0, viewRole).toInt();
    const auto& event = current->event;
    const auto* detail = view < 0 ? nullptr : &event.views[view];
    const std::string* text = nullptr;
    if (field == 0) text = detail && !detail->latex.empty() ? &detail->latex : &event.latex;
    else if (field == 1) text = detail && !detail->source.empty() ? &detail->source : &event.source;
    else text = detail && !detail->text.empty() ? &detail->text : &event.text;
    if (!text->empty()) QApplication::clipboard()->setText(QString::fromStdString(*text));
}

}
