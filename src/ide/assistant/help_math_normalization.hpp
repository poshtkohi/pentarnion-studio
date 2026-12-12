#pragma once

#include <QChar>
#include <QString>
#include <QStringView>
#include <vector>

namespace penta::assistant::detail {
namespace help_math {

inline bool commandLetter(QChar ch) {
    return (ch >= u'a' && ch <= u'z') || (ch >= u'A' && ch <= u'Z');
}

inline qsizetype skipSpaces(QStringView source, qsizetype position) {
    while (position < source.size() && source[position].isSpace()) ++position;
    return position;
}

inline qsizetype commandEnd(QStringView source, qsizetype slash) {
    auto end = slash + 1;
    if (end == source.size()) return end;
    if (!commandLetter(source[end])) return end + 1;
    while (end < source.size() && commandLetter(source[end])) ++end;
    return end;
}

inline bool takesOneArgument(QStringView command) {
    return command == u"dot" || command == u"ddot" || command == u"bar" || command == u"hat" ||
           command == u"vec" || command == u"tilde" || command == u"overline" || command == u"underline" ||
           command == u"widehat" || command == u"widetilde" || command == u"sqrt" ||
           command == u"mathrm" || command == u"mathit" || command == u"mathbf" || command == u"mathsf" ||
           command == u"mathtt" || command == u"mathbb" || command == u"mathcal" || command == u"mathfrak";
}

// A control sequence or one Unicode character can be the argument of these TeX commands.
inline qsizetype unbracedArgumentEnd(QStringView source, qsizetype start) {
    if (start == source.size()) return start;
    const auto ch = source[start];
    if (ch == u'{' || ch == u'}' || ch == u'^' || ch == u'_' || ch == u'&' || ch == u'$') return start;
    if (ch == u'\\') {
        if (start + 1 == source.size() || source[start + 1] == u'\\') return start;
        return commandEnd(source, start);
    }
    return start + (ch.isHighSurrogate() && start + 1 < source.size() && source[start + 1].isLowSurrogate() ? 2 : 1);
}

} // namespace help_math

// Adapt a small set of conventional TeX spellings to the existing Help math renderer.
// The original formula remains available for copying; the normal result is still validated by renderMathText.
inline QString normalizeHelpMath(QStringView source) {
    using namespace help_math;
    QString result;
    result.reserve(source.size());
    std::vector<bool> romanGroups(1, false);
    for (qsizetype position = 0; position < source.size();) {
        const auto ch = source[position];
        if (ch != u'\\') {
            if (ch == u'{') romanGroups.push_back(false);
            if (ch == u'}' && romanGroups.size() > 1) {
                if (romanGroups.back()) result += u'}';
                romanGroups.pop_back();
            }
            result += ch;
            ++position;
            continue;
        }

        const auto end = commandEnd(source, position);
        const auto spelling = source.sliced(position, end - position);
        const auto command = spelling.sliced(1);
        position = end;
        if (command == u"lVert" || command == u"rVert") {
            result += QStringLiteral("\\|");
            continue;
        }
        if (command == u"bigl" || command == u"Bigl" || command == u"biggl" || command == u"Biggl") {
            result += QStringLiteral("\\left");
            continue;
        }
        if (command == u"bigr" || command == u"Bigr" || command == u"biggr" || command == u"Biggr") {
            result += QStringLiteral("\\right");
            continue;
        }
        if (command == u"Re" || command == u"Im" || command == u"deg" || command == u"ker" || command == u"sup") {
            result += QStringLiteral("\\operatorname{") + command + u'}';
            continue;
        }
        if (command == u"rm") {
            if (!romanGroups.back()) {
                result += QStringLiteral("\\mathrm{");
                romanGroups.back() = true;
            }
            position = skipSpaces(source, position);
            continue;
        }

        result += spelling;
        const auto argument = skipSpaces(source, position);
        if (command == u"begin" || command == u"end") {
            const auto rest = source.sliced(argument);
            if (rest.startsWith(u"{smallmatrix}")) {
                result += QStringLiteral("{matrix}");
                position = argument + QStringView(u"{smallmatrix}").size();
            } else if (rest.startsWith(u"{psmallmatrix}")) {
                result += QStringLiteral("{pmatrix}");
                position = argument + QStringView(u"{psmallmatrix}").size();
            }
        } else if (takesOneArgument(command) && !(command == u"sqrt" && argument < source.size() && source[argument] == u'[')) {
            const auto argumentEnd = unbracedArgumentEnd(source, argument);
            if (argumentEnd > argument) {
                result += u'{';
                result += source.sliced(argument, argumentEnd - argument);
                result += u'}';
                position = argumentEnd;
            }
        }
    }
    if (romanGroups.front()) result += u'}';
    return result;
}

} // namespace penta::assistant::detail
