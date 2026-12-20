#include "help_article_browser.hpp"
#include "help_math_normalization.hpp"
#include "help_navigation.hpp"
#include "ide/syntax_highlighter.hpp"
#include "ide/math_text_renderer.hpp"
#include "ide/worksheet_format.hpp"
#include <QCryptographicHash>
#include <QFontInfo>
#include <QFontMetrics>
#include <QHash>
#include <QMimeData>
#include <QPointer>
#include <QSet>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextLayout>
#include <QTimer>
#include <algorithm>
#include <optional>
#include <utility>

namespace penta::assistant {
namespace {
QString topicLink(const QString& id, const QString& label) {
    return QStringLiteral("<a href=\"penta-help://topic/") + id.toHtmlEscaped() +
        QStringLiteral("\">") + label.toHtmlEscaped() + QStringLiteral("</a>");
}
QString topicLink(const CopilotReference& ref) { return topicLink(ref.id, ref.title); }
const CopilotReference* findTopic(const QList<CopilotReference>& topics, const QString& id) {
    const auto found = std::find_if(topics.cbegin(), topics.cend(),
        [&](const auto& topic) { return topic.id == id; });
    return found == topics.cend() ? nullptr : &*found;
}

bool escapedAt(QStringView text, qsizetype position) {
    qsizetype first = position;
    while (first > 0 && text[first - 1] == u'\\') --first;
    return (position - first) % 2 != 0;
}

struct InlineEquation {
    QStringView source;
    qsizetype end;
};

std::optional<InlineEquation> inlineEquationAt(QStringView text, qsizetype position) {
    const bool parentheses = text.sliced(position).startsWith(u"\\(");
    const bool dollars = text[position] == u'$' && position + 1 < text.size() &&
        text[position + 1] != u'$' && !text[position + 1].isSpace() &&
        (position == 0 || text[position - 1] != u'$');
    if ((!parentheses && !dollars) || escapedAt(text, position)) return std::nullopt;
    const auto start = position + (parentheses ? 2 : 1);
    const QStringView delimiter = parentheses ? u"\\)" : u"$";
    for (auto end = text.indexOf(delimiter, start); end >= start && end - start <= 1024;
         end = text.indexOf(delimiter, end + delimiter.size())) {
        if (escapedAt(text, end)) continue;
        if (end == start || (dollars && (text[end - 1].isSpace() ||
            (end + 1 < text.size() && (text[end + 1] == u'$' || text[end + 1].isDigit())))))
            return std::nullopt;
        const auto source = text.sliced(start, end - start);
        if (dollars && source.contains(u'\x60')) return std::nullopt;
        return InlineEquation{source, end + delimiter.size()};
    }
    return std::nullopt;
}

std::optional<QString> displayEquationAt(const QStringList& lines, qsizetype& row, QStringView first) {
    const auto finish = first.startsWith(u"\\[") ? QStringView(u"\\]") :
        first.startsWith(u"$$") ? QStringView(u"$$") : QStringView();
    if (finish.isEmpty()) return std::nullopt;
    QString source;
    for (auto i = row; i < lines.size(); ++i) {
        auto line = i == row ? first.sliced(2).trimmed() : QStringView(lines.at(i)).trimmed();
        if (line.startsWith(u"\x60\x60\x60")) return std::nullopt;
        const bool closed = line.endsWith(finish) && !escapedAt(line, line.size() - finish.size());
        if (closed) line = line.chopped(finish.size());
        if (source.size() + line.size() > 1024) return std::nullopt;
        if (!source.isEmpty()) source += u' ';
        source += line;
        if (closed) {
            if (source.trimmed().isEmpty()) return std::nullopt;
            row = i;
            return source;
        }
    }
    return std::nullopt;
}

QStringList tableCells(QStringView line) {
    line = line.trimmed();
    if (!line.contains(QLatin1Char('|'))) return {};
    if (line.startsWith(QLatin1Char('|'))) line = line.sliced(1);
    if (line.endsWith(QLatin1Char('|'))) line = line.chopped(1);
    QStringList cells;
    QString cell;
    bool code = false;
    for (qsizetype index = 0; index < line.size(); ++index) {
        if (!code) {
            if (const auto equation = inlineEquationAt(line, index)) {
                cell += line.sliced(index, equation->end - index);
                index = equation->end - 1;
                continue;
            }
        }
        const auto ch = line.at(index);
        if (ch == QLatin1Char('\\') && index + 1 < line.size() && line.at(index + 1) == QLatin1Char('|')) {
            cell += line.at(++index);
        } else if (ch == QLatin1Char('|') && !code) {
            cells << cell.trimmed();
            cell.clear();
        } else {
            if (ch == QLatin1Char('`')) code = !code;
            cell += ch;
        }
    }
    cells << cell.trimmed();
    return cells;
}
QString codeHtml(const QString& source){
    const auto bounded=source.left(48*1024);
    QTextDocument document;document.setPlainText(bounded);SyntaxHighlighter highlighter(&document);highlighter.setDocument(&document);highlighter.rehighlight();
    QString html=QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"9\" bgcolor=\"#f3f7fa\"><tr><td><pre style=\"white-space:pre-wrap;font-family:Consolas,'DejaVu Sans Mono',monospace;margin:0;\">");
    for(auto block=document.begin();block.isValid();block=block.next()){
        const auto text=block.text();int at=0;
        if(block.layout())for(const auto& run:block.layout()->formats()){
            const int first=std::max(at,run.start),end=std::min<int>(text.size(),run.start+run.length);if(first>=end)continue;
            html+=text.mid(at,first-at).toHtmlEscaped();
            const auto color=run.format.foreground().color();
            html+=QStringLiteral("<span style=\"color:%1;\">%2</span>").arg(color.isValid()?color.name():QStringLiteral("#203746"),text.mid(first,end-first).toHtmlEscaped());at=end;
        }
        html+=text.mid(at).toHtmlEscaped();if(block.next().isValid())html+=QLatin1Char('\n');
    }
    return html+QStringLiteral("</pre></td></tr></table>");
}
bool heading(const QString& line){
    static const QRegularExpression named(QStringLiteral("^(Syntax|Description|Examples?|Notes|Arguments|Returns|See also|Related topics|Language reference|Getting started|Scientific computing|Desktop controls)$"),QRegularExpression::CaseInsensitiveOption);
    return named.match(line).hasMatch()||((line.size()<110)&&line.contains(QRegularExpression(QStringLiteral("[A-Z]")))&&!line.contains(QRegularExpression(QStringLiteral("[a-z]")))&&!line.endsWith(';'));
}
QString pageStyle(){return QStringLiteral("<style>body{color:#243746;font-family:'Segoe UI','Noto Sans',sans-serif;font-size:10pt;}h1{font-size:20pt;color:#145579;margin:0 0 14px 0;}h2{font-size:13pt;color:#145579;margin:18px 0 8px 0;}h3{font-size:11pt;color:#145579;margin:16px 0 5px 0;}p{margin:0 0 11px 0;line-height:1.35;}a{color:#0879b8;text-decoration:none;}code{font-family:Consolas,'DejaVu Sans Mono',monospace;color:#155474;}li{margin-bottom:7px;}.meta{color:#6a7d8c;font-size:9pt;}</style>");}

QFont fontForDescent(QFont font, int equationDescent) {
    if (QFontMetrics(font).descent() >= equationDescent) return font;
    // An inline image aligned to the baseline reserves its format font's descent.
    // Use the smallest suitable size so deep fractions can fit on their text line.
    int lower = std::max(1, QFontInfo(font).pixelSize());
    int upper = std::max(lower, 4 * equationDescent);
    font.setPixelSize(upper);
    while (QFontMetrics(font).descent() < equationDescent && upper < 4096) {
        upper = std::min(4096, 2 * upper);
        font.setPixelSize(upper);
    }
    while (lower < upper) {
        const int candidate = lower + (upper - lower) / 2;
        font.setPixelSize(candidate);
        if (QFontMetrics(font).descent() >= equationDescent) upper = candidate;
        else lower = candidate + 1;
    }
    font.setPixelSize(upper);
    return font;
}

int inkDescent(const QImage& image, int ascent) {
    for (int row = image.height() - 1; row >= ascent; --row) {
        const auto* pixel = reinterpret_cast<const QRgb*>(image.constScanLine(row));
        if (std::any_of(pixel, pixel + image.width(), [](QRgb color) { return qAlpha(color) != 0; }))
            return row + 1 - ascent;
    }
    return 0;
}
}
HelpArticleBrowser::HelpArticleBrowser(QWidget* parent):QTextBrowser(parent){
    setOpenLinks(false);setOpenExternalLinks(false);setLineWrapMode(QTextEdit::WidgetWidth);
    document()->setDocumentMargin(16);m_resize=new QTimer(this);m_resize->setSingleShot(true);m_resize->setInterval(90);
    connect(m_resize,&QTimer::timeout,this,[this]{if(!m_reference.id.isEmpty()&&!m_images.isEmpty())render(true);});
}
void HelpArticleBrowser::showReference(const CopilotReference& reference,const QList<CopilotReference>& catalogue){m_resize->stop();m_reference=reference;m_catalogue=catalogue;render(false);}
QString HelpArticleBrowser::mathHtml(const QString& source,bool display){
    const auto fallback=QStringLiteral("<code>")+source.toHtmlEscaped()+QStringLiteral("</code>");
    if(source.trimmed().isEmpty()||source.size()>1024)return fallback;
    const auto key = (display ? QStringLiteral("penta-help:/math/display/") : QStringLiteral("penta-help:/math/inline/")) +
        QString::fromLatin1(QCryptographicHash::hash(source.toUtf8(), QCryptographicHash::Sha256).toHex());
    auto cached = m_images.constFind(key);
    if (cached == m_images.cend()) {
        if (m_images.size() >= 128) return fallback;
        const auto color = QColor(QStringLiteral("#243746"));
        auto equation = renderHelpEquation(source, font(), color);
        if (equation.image.isNull()) {
            const auto normalized = detail::normalizeHelpMath(source);
            if (normalized != source) equation = renderHelpEquation(normalized, font(), color);
        }
        if (equation.image.isNull()) return fallback;
        auto image = equation.image;
        const int available = std::max(1, viewport()->width() - 44);
        if (image.width() > available)
            image = image.scaledToWidth(available, Qt::SmoothTransformation);
        if (image.isNull()) return fallback;

        QFont inlineFont = font();
        if (!display) {
            const int ascent = qRound(qreal(equation.baseline) * image.height() / equation.image.height());
            const int descent = inkDescent(image, ascent);
            inlineFont = fontForDescent(inlineFont, descent);
            const int reservedDescent = QFontMetrics(inlineFont).descent();
            if (reservedDescent < descent) return fallback;
            if (image.height() != ascent + reservedDescent) {
                image = image.copy(0, 0, image.width(), std::max(1, ascent + reservedDescent));
                if (image.isNull()) return fallback;
            }
        }
        if (image.sizeInBytes() > 16 * 1024 * 1024 - m_imageBytes) return fallback;
        m_imageBytes += image.sizeInBytes();
        cached = m_images.insert(key, {std::move(image), source, inlineFont, display});
    }
    const auto html = QStringLiteral("<img src=\"%1\" width=\"%2\" height=\"%3\" alt=\"%4\" />")
        .arg(key).arg(cached->image.width()).arg(cached->image.height()).arg(source.toHtmlEscaped());
    return display?QStringLiteral("<p align=\"center\">")+html+QStringLiteral("</p>"):html;
}

void HelpArticleBrowser::alignInlineMath() {
    // QTextDocument's HTML image importer cannot set AlignBaseline.
    QList<QPair<int, QTextImageFormat>> formats;
    for (auto block = document()->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            const auto format = fragment.charFormat();
            if (!format.isImageFormat()) continue;
            auto image = format.toImageFormat();
            const auto cached = m_images.constFind(image.name());
            if (cached == m_images.cend() || cached->display) continue;
            image.setFont(cached->inlineFont);
            image.setVerticalAlignment(QTextCharFormat::AlignBaseline);
            formats.append({fragment.position(), std::move(image)});
        }
    }
    QTextCursor cursor(document());
    cursor.beginEditBlock();
    for (const auto& [position, format] : formats) {
        cursor.setPosition(position);
        cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        cursor.setCharFormat(format);
    }
    cursor.endEditBlock();
}
QString HelpArticleBrowser::inlineHtml(const QString& text){
    static const QRegularExpression internalLink(
        QStringLiteral(R"(\[([^\]\r\n]{1,256})\]\(penta-help://topic/([A-Za-z0-9_-]{1,128})\))"));
    // Resolve a documented guide or example only against the local, pre-indexed
    // catalogue. Links use topic IDs and cannot open files, run code or fetch URLs.
    static const QRegularExpression localLink(
        QStringLiteral(R"(\[([^\]\r\n]{1,256})\]\(((?:examples|docs|specs)/[A-Za-z0-9_./-]{1,384})\))"));
    QString html;for(qsizetype at=0;at<text.size();){
        if (text[at] == '[') {
            const auto link = internalLink.match(text, at, QRegularExpression::NormalMatch,
                QRegularExpression::AnchorAtOffsetMatchOption);
            if (link.hasMatch()) {
                const auto id = link.captured(2);
                html += findTopic(m_catalogue, id)
                    ? topicLink(id, link.captured(1)) : link.captured().toHtmlEscaped();
                at = link.capturedEnd();
                continue;
            }
            const auto local = localLink.match(text, at, QRegularExpression::NormalMatch,
                QRegularExpression::AnchorAtOffsetMatchOption);
            if (local.hasMatch()) {
                const auto file = local.captured(2);
                const auto path = file + QLatin1Char(':');
                const auto entry = std::find_if(m_catalogue.cbegin(), m_catalogue.cend(), [&](const auto& ref) {
                    return ref.id.startsWith(QStringLiteral("PENTA-doc-")) &&
                        (ref.location == file || ref.location.startsWith(path));
                });
                html += entry == m_catalogue.cend() ? local.captured(1).toHtmlEscaped()
                    : topicLink(entry->id, local.captured(1));
                at = local.capturedEnd();
                continue;
            }
        }
        if(text[at]=='`'){
            const auto end=text.indexOf('`',at+1);
            if(end>at){
                const auto label=text.mid(at+1,end-at-1);
                const auto id=QStringLiteral("PENTA-command-")+label;
                const auto* found = findTopic(m_catalogue, id);
                html+=QStringLiteral("<code>")+(found&&found->id!=m_reference.id
                    ? topicLink(*found) : label.toHtmlEscaped())+QStringLiteral("</code>");
                at=end+1;
                continue;
            }
        }

        if (const auto equation = inlineEquationAt(text, at)) {
            html += mathHtml(equation->source.toString());
            at = equation->end;
            continue;
        }
        html+=QString(text[at++]).toHtmlEscaped();
    }
    return html;
}
QString HelpArticleBrowser::bodyHtml(const QString& body){
    static const QRegularExpression divider(QStringLiteral("^:?-{3,}:?$"));
    static const QRegularExpression ordered(QStringLiteral(R"(^([1-9][0-9]{0,4})\.\s+(.+)$)"));
    enum class List { None, Bullet, Numbered };
    const auto lines = body.split('\n');
    QString html, paragraph, code;
    bool fenced = false;
    List list = List::None;
    const auto flushParagraph = [&] {
        if (paragraph.isEmpty()) return;
        html += QStringLiteral("<p>") + inlineHtml(paragraph) + QStringLiteral("</p>");
        paragraph.clear();
    };
    const auto closeList = [&] {
        if (list != List::None)
            html += list == List::Numbered ? QStringLiteral("</ol>") : QStringLiteral("</ul>");
        list = List::None;
    };
    const auto flush = [&] { flushParagraph(); closeList(); };
    for (qsizetype row = 0; row < lines.size(); ++row) {
        const auto& original = lines.at(row);
        const auto line=original.trimmed();
        if(line.startsWith(QStringLiteral("```"))){flush();if(fenced){html+=codeHtml(code);code.clear();}fenced=!fenced;continue;}
        if(fenced){if(!code.isEmpty())code+='\n';code+=original;continue;}
        if(line.isEmpty()){flush();continue;}
        if (const auto equation = displayEquationAt(lines, row, line)) {
            flush();
            html += mathHtml(*equation, true);
            continue;
        }
        const auto cells = tableCells(line);
        if (cells.size() >= 2 && row + 1 < lines.size()) {
            const auto separators = tableCells(lines.at(row + 1));
            if (separators.size() == cells.size() && std::all_of(separators.begin(), separators.end(),
                    [&](const auto& cell) { return divider.match(cell).hasMatch(); })) {
                flush();
                html += QStringLiteral("<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" "
                    "style=\"border-color:#c4d3df;\"><tr bgcolor=\"#ecf4f8\">");
                for (const auto& cell : cells)
                    html += QStringLiteral("<th>") + inlineHtml(cell) + QStringLiteral("</th>");
                html += QStringLiteral("</tr>");
                ++row;
                while (row + 1 < lines.size()) {
                    const auto values = tableCells(lines.at(row + 1));
                    if (values.size() != cells.size()) break;
                    html += QStringLiteral("<tr>");
                    for (qsizetype column = 0; column < values.size(); ++column) {
                        const auto& alignment = separators.at(column);
                        const auto style = alignment.endsWith(QLatin1Char(':'))
                            ? (alignment.startsWith(QLatin1Char(':')) ? QStringLiteral(" align=\"center\"")
                                                                    : QStringLiteral(" align=\"right\""))
                            : QString{};
                        html += QStringLiteral("<td") + style + QStringLiteral(">") +
                            inlineHtml(values.at(column)) + QStringLiteral("</td>");
                    }
                    html += QStringLiteral("</tr>");
                    ++row;
                }
                html += QStringLiteral("</table>");
                continue;
            }
        }
        const auto number = ordered.match(line);
        const bool bullet = line.startsWith(QStringLiteral("- ")) || line.startsWith(QStringLiteral("* "));
        if (number.hasMatch() || bullet) {
            flushParagraph();
            const auto style = bullet ? List::Bullet : List::Numbered;
            if (list != style) {
                closeList();
                list = style;
                html += bullet ? QStringLiteral("<ul>") :
                    QStringLiteral("<ol start=\"") + number.captured(1) + QStringLiteral("\">");
            }
            html += QStringLiteral("<li>") + inlineHtml(bullet ? line.mid(2) : number.captured(2)) +
                QStringLiteral("</li>");
            continue;
        }
        if(line.startsWith('#')||heading(line)){flush();auto title=line;while(title.startsWith('#'))title.remove(0,1);html+=QStringLiteral("<h2>")+inlineHtml(title.trimmed())+QStringLiteral("</h2>");continue;}
        closeList();
        if(!paragraph.isEmpty())paragraph+=' ';
        paragraph+=line;
    }
    flush();if(!code.isEmpty())html+=codeHtml(code);return html;
}
void HelpArticleBrowser::render(bool preserveView){
    const auto cursor=textCursor();const int position=cursor.position(),anchor=cursor.anchor(),scroll=verticalScrollBar()->value();const auto oldPlain=toPlainText();
    m_images.clear();m_imageBytes=0;
    auto* fresh=new QTextDocument(this);fresh->setDefaultFont(font());fresh->setDocumentMargin(16);QPointer<QTextDocument> previous=document();setDocument(fresh);if(previous&&previous->parent()==this)delete previous;
    QString html=pageStyle()+QStringLiteral("<h1>")+m_reference.title.toHtmlEscaped()+QStringLiteral("</h1>");
    if(m_reference.id==QStringLiteral("PENTA-home")){
        html+=bodyHtml(m_reference.text);
        html+=QStringLiteral("<h2>")+tr("Browse documentation")+QStringLiteral("</h2>");
        QHash<QString, const CopilotReference*> topics;
        for (const auto& ref : std::as_const(m_catalogue)) topics.insert(ref.id, &ref);
        for (const auto& group : helpGroups) {
            html+=QStringLiteral("<h3>")+QString::fromUtf8(group.title).toHtmlEscaped()+QStringLiteral("</h3><p>")+
                QString::fromUtf8(group.description).toHtmlEscaped()+QStringLiteral("</p><ul>");
            for (const auto* id : group.topics) {
                if (const auto* ref=topics.value(QString::fromUtf8(id)))
                    html+=QStringLiteral("<li>")+topicLink(*ref)+QStringLiteral("</li>");
            }
            html+=QStringLiteral("</ul>");
        }
    }else if(m_reference.id==QStringLiteral("PENTA-language")){
        html+=bodyHtml(m_reference.text);
        html+=QStringLiteral("<h2>")+tr("Language sections")+QStringLiteral("</h2><ul>");
        int count=0;
        for(const auto& ref:m_catalogue){
            if(!ref.location.startsWith(QStringLiteral("language.txt:")))continue;
            html+=QStringLiteral("<li>")+topicLink(ref)+QStringLiteral("</li>");
            if(++count>=180)break;
        }
        html+=QStringLiteral("</ul><h2>Command reference</h2><p>Choose a command group in Contents or search for a command by name.</p>");

    }else if(m_reference.id==QStringLiteral("PENTA-core-programming")){
        html+=bodyHtml(m_reference.text)+QStringLiteral("<h2>")+tr("Topics")+QStringLiteral("</h2><ul>");
        for(const auto* id:std::span(coreProgramming).subspan(1)){
            const auto topic=QString::fromLatin1(id);
            const auto found=std::find_if(m_catalogue.cbegin(),m_catalogue.cend(),[&](const auto& ref){return ref.id==topic;});
            if(found!=m_catalogue.cend())html+=QStringLiteral("<li>")+topicLink(*found)+QStringLiteral("</li>");
        }
        html+=QStringLiteral("</ul>");
    }else if (const auto* children = helpChildren(m_reference.id)) {
        html += bodyHtml(m_reference.text);
        QString childLinks;
        for (const auto* id : children->topics) {
            if (const auto* ref = findTopic(m_catalogue, QString::fromLatin1(id)))
                childLinks += QStringLiteral("<li>") + topicLink(*ref) + QStringLiteral("</li>");
        }
        if (!childLinks.isEmpty())
            html += QStringLiteral("<h2>") + tr(children->heading).toHtmlEscaped() +
                QStringLiteral("</h2><ul>") + childLinks + QStringLiteral("</ul>");
    }else if(m_reference.title.startsWith(QStringLiteral("Example: "))){
        const auto relative=m_reference.title.mid(QStringLiteral("Example: ").size());
        if(relative.endsWith(QStringLiteral(".pw"))){
            html+=QStringLiteral("<p class=\"meta\">Code groups from a Studio worksheet.</p>");
            if(worksheet::enabled)
                html+=QStringLiteral("<p><a href=\"penta-help://worksheet/")+relative.toHtmlEscaped()+
                    QStringLiteral("\">Open example worksheet</a></p>");
        }else html+=QStringLiteral("<p class=\"meta\">Runnable .p source.</p>");
        html+=codeHtml(m_reference.text);
    }else html+=bodyHtml(m_reference.text);
    QString links;int related=0;
    const QRegularExpression path(QStringLiteral("(?:specs|examples|docs)/[A-Za-z0-9_./-]+"));auto paths=path.globalMatch(m_reference.text);QSet<QString> included;
    while(paths.hasNext()&&related<10){auto prefix=paths.next().captured();while(prefix.endsWith('.')||prefix.endsWith('/'))prefix.chop(1);for(const auto& ref:m_catalogue){
        const auto location=ref.location.section(':',0,0);if(ref.id!=m_reference.id&&!included.contains(ref.id)&&(location==prefix||location.startsWith(prefix+'/'))){included.insert(ref.id);links+=QStringLiteral("<li>")+topicLink(ref)+QStringLiteral("</li>");if(++related==10)break;}
    }}
    if(m_reference.id.startsWith(QStringLiteral("PENTA-command-"))){
        const auto command=m_reference.id.mid(QStringLiteral("PENTA-command-").size());
        const QRegularExpression called(QStringLiteral("(?<![A-Za-z0-9_])")+QRegularExpression::escape(command)+QStringLiteral("\\s*[\\(;]"));
        QList<CopilotReference> examples;for(const auto& ref:m_catalogue)if(ref.title.startsWith(QStringLiteral("Example: "))&&!included.contains(ref.id)&&called.match(ref.text).hasMatch())examples.append(ref);
        std::stable_sort(examples.begin(),examples.end(),[](const auto& a,const auto& b){return a.text.size()<b.text.size();});
        for(int index=0;index<std::min<int>(3,examples.size())&&related<10;++index){links+=QStringLiteral("<li>")+topicLink(examples[index])+QStringLiteral("</li>");++related;}
    }
    if(!links.isEmpty())html+=QStringLiteral("<h2>Examples and detailed contracts</h2><ul>")+links+QStringLiteral("</ul>");
    html+=QStringLiteral("<p class=\"meta\">")+m_reference.location.toHtmlEscaped()+QStringLiteral(" · Local documentation · ")+m_reference.id.toHtmlEscaped()+QStringLiteral("</p>");
    setHtml(html);alignInlineMath();setProperty("helpMathImageCount",m_images.size());setProperty("helpMathRasterBytes",m_imageBytes);setProperty("helpFormatted",true);
    if(preserveView&&oldPlain==toPlainText()){QTextCursor restored(document());restored.setPosition(std::clamp(anchor,0,document()->characterCount()-1));restored.setPosition(std::clamp(position,0,document()->characterCount()-1),QTextCursor::KeepAnchor);setTextCursor(restored);verticalScrollBar()->setValue(scroll);}else moveCursor(QTextCursor::Start);
}
QVariant HelpArticleBrowser::loadResource(int type,const QUrl& url){if(type==QTextDocument::ImageResource){const auto found=m_images.constFind(url.toString());if(found!=m_images.cend())return found->image;}return {};}
QMimeData* HelpArticleBrowser::createMimeDataFromSelection()const{
    auto* mime=QTextBrowser::createMimeDataFromSelection();const auto selection=textCursor();if(!selection.hasSelection())return mime;
    QString text;const int begin=selection.selectionStart(),end=selection.selectionEnd();for(auto block=document()->findBlock(begin);block.isValid()&&block.position()<end;block=block.next()){
        for(auto it=block.begin();!it.atEnd();++it){const auto fragment=it.fragment();if(!fragment.isValid())continue;const int from=std::max(begin,fragment.position()),to=std::min(end,fragment.position()+fragment.length());if(to<=from)continue;const auto format=fragment.charFormat();if(format.isImageFormat()){const auto image=m_images.constFind(format.toImageFormat().name());if(image!=m_images.cend())text+=image->source;}else text+=fragment.text().mid(from-fragment.position(),to-from);}
        if(block.position()+block.length()-1<end&&block.next().isValid())text+='\n';
    }mime->setText(text);return mime;
}
void HelpArticleBrowser::resizeEvent(QResizeEvent* event){QTextBrowser::resizeEvent(event);if(!m_images.isEmpty())m_resize->start();}
}
