#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime {
struct AxisLimits {double lower=0,upper=1;bool operator==(const AxisLimits&)const=default;};
struct PlotStyle {
    bool hold=false,legendVisible=true,legendBox=true,equalUnits=false;
    bool gridVisible=true,contextVisible=true;
    double lineWidth=2.2,fontSize=12;
    std::string lineStyle="solid",fontFamily="sans",legendLocation="auto";
    std::vector<std::array<double,3>> colors;
    std::vector<std::string> legendLabels;
    std::array<std::optional<AxisLimits>,3> limits;
    std::optional<AxisLimits> colorLimits;
    std::optional<double> legendFontSize;
    std::size_t legendColumns=0;
    // The box center in normalized axes coordinates, measured from the lower left.
    std::optional<std::array<double,2>> legendPosition;
    bool titleNearAxes=false;
    std::vector<std::array<double,3>> colorMap;
    bool operator==(const PlotStyle&)const=default;
};
// A property patch changes only explicitly supplied values. In limits, a set
// flag with an empty value restores automatic bounds for that coordinate.
struct PlotStylePatch {
    std::optional<bool> hold,legendVisible,legendBox,equalUnits,gridVisible,contextVisible;
    std::optional<double> lineWidth,fontSize;
    std::optional<std::string> lineStyle,fontFamily,legendLocation;
    std::optional<std::vector<std::array<double,3>>> colors;
    std::optional<std::vector<std::string>> legendLabels;
    std::array<bool,3> limitsSet{};
    std::array<std::optional<AxisLimits>,3> limits;
    bool colorLimitsSet=false;
    std::optional<AxisLimits> colorLimits;
    std::optional<double> legendFontSize;
    std::optional<std::size_t> legendColumns;
    bool legendPositionSet=false;
    std::optional<std::array<double,2>> legendPosition;
    std::optional<bool> titleNearAxes;
    std::optional<std::vector<std::array<double,3>>> colorMap;
};
inline void validatePlotStyle(const PlotStyle& s){
    if(!std::isfinite(s.lineWidth)||s.lineWidth<.1||s.lineWidth>20||!std::isfinite(s.fontSize)||s.fontSize<6||s.fontSize>72)throw std::invalid_argument("Plot line width must be 0.1..20 and font size 6..72.");
    if(s.legendFontSize&&(!std::isfinite(*s.legendFontSize)||*s.legendFontSize<6||*s.legendFontSize>72))
        throw std::invalid_argument("Legend font size must be 6..72 points.");
    if(s.lineStyle!="solid"&&s.lineStyle!="dash"&&s.lineStyle!="dot"&&s.lineStyle!="dashdot")throw std::invalid_argument("Line style must be solid, dash, dot or dashdot.");
    if(s.fontFamily!="sans"&&s.fontFamily!="serif"&&s.fontFamily!="mono")throw std::invalid_argument("Font family must be sans, serif or mono.");
    if(s.legendLocation!="auto"&&s.legendLocation!="northeast"&&s.legendLocation!="northwest"&&s.legendLocation!="southeast"&&s.legendLocation!="southwest"&&s.legendLocation!="outside"&&s.legendLocation!="eastoutside")throw std::invalid_argument("Unsupported legend location.");
    if(s.legendColumns>12)throw std::invalid_argument("Legend columns must be 0 (automatic) or 1..12.");
    if(s.legendPosition && std::any_of(s.legendPosition->begin(),s.legendPosition->end(),
        [](double coordinate){return !std::isfinite(coordinate)||coordinate<0||coordinate>1;}))
        throw std::invalid_argument("Legend position coordinates must be finite values from 0 to 1.");
    if(s.colors.size()>256||s.legendLabels.size()>256)throw std::invalid_argument("Plot palettes and legend labels are limited to 256 entries.");
    for(const auto& c:s.colors)for(double value:c)if(!std::isfinite(value)||value<0||value>1)throw std::invalid_argument("RGB palette entries must be finite values from 0 to 1.");
    if(!s.colorMap.empty()){
        if(s.colorMap.size()<2||s.colorMap.size()>256)
            throw std::invalid_argument("A color map requires 2..256 RGB rows.");
        for(const auto& color:s.colorMap)for(double channel:color)
            if(!std::isfinite(channel)||channel<0||channel>1)
                throw std::invalid_argument("Color map RGB entries must be finite values from 0 to 1.");
    }
    std::size_t textBytes=0;for(const auto& label:s.legendLabels){textBytes+=label.size();if(label.size()>4096||textBytes>65536)throw std::invalid_argument("Legend labels exceed their bounded text budget.");}
    for(const auto& limit:s.limits)if(limit&&(!std::isfinite(limit->lower)||!std::isfinite(limit->upper)||limit->lower>=limit->upper))throw std::invalid_argument("Axis limits require two finite increasing values.");
    if(s.colorLimits&&(!std::isfinite(s.colorLimits->lower)||!std::isfinite(s.colorLimits->upper)||s.colorLimits->lower>=s.colorLimits->upper))throw std::invalid_argument("Color limits require finite increasing values.");
}
inline PlotStyle patchedPlotStyle(PlotStyle s,const PlotStylePatch& p){
    if(p.hold)s.hold=*p.hold;
    if(p.legendVisible)s.legendVisible=*p.legendVisible;
    if(p.legendBox)s.legendBox=*p.legendBox;
    if(p.equalUnits)s.equalUnits=*p.equalUnits;
    if(p.gridVisible)s.gridVisible=*p.gridVisible;
    if(p.contextVisible)s.contextVisible=*p.contextVisible;
    if(p.lineWidth)s.lineWidth=*p.lineWidth;
    if(p.fontSize)s.fontSize=*p.fontSize;
    if(p.legendFontSize)s.legendFontSize=p.legendFontSize;
    if(p.legendColumns)s.legendColumns=*p.legendColumns;
    if(p.titleNearAxes)s.titleNearAxes=*p.titleNearAxes;
    if(p.lineStyle)s.lineStyle=*p.lineStyle;
    if(p.fontFamily)s.fontFamily=*p.fontFamily;
    if(p.legendLocation){
        s.legendLocation=*p.legendLocation;
        s.legendPosition.reset();
    }
    if(p.legendPositionSet||p.legendPosition)s.legendPosition=p.legendPosition;
    if(p.colors)s.colors=*p.colors;
    if(p.colorMap)s.colorMap=*p.colorMap;
    if(p.legendLabels)s.legendLabels=*p.legendLabels;
    for(std::size_t k=0;k<3;++k)if(p.limitsSet[k])s.limits[k]=p.limits[k];
    if(p.colorLimitsSet)s.colorLimits=p.colorLimits;
    validatePlotStyle(s);return s;
}
inline std::array<double,3> plotColor(const PlotStyle& s,std::size_t index){
    static constexpr std::array<std::array<double,3>,8> defaults{{{.12,.36,.78},{.88,.30,.08},{.10,.58,.28},{.53,.22,.68},{.03,.57,.66},{.73,.14,.40},{.60,.43,.06},{.30,.34,.39}}};
    return s.colors.empty()?defaults[index%defaults.size()]:s.colors[index%s.colors.size()];
}
// Called for a configured scalar color map, from its lowest to highest RGB row.
inline std::array<double,3> plotScalarColor(const PlotStyle& style,double fraction){
    const auto& map=style.colorMap;
    const double position=std::clamp(fraction,0.0,1.0)*static_cast<double>(map.size()-1);
    const auto first=std::min(static_cast<std::size_t>(position),map.size()-2);
    const double amount=position-static_cast<double>(first);
    return {std::lerp(map[first][0],map[first+1][0],amount),
            std::lerp(map[first][1],map[first+1][1],amount),
            std::lerp(map[first][2],map[first+1][2],amount)};
}
inline std::string plotLegendLabel(const PlotStyle& s,std::size_t index,const std::string& fallback){return index<s.legendLabels.size()?s.legendLabels[index]:fallback;}
inline std::string plotDisplayText(std::string_view value) {
    const auto wordCharacter=[](unsigned char character) {
        return character>=128||character=='_'||(character>='A'&&character<='Z')
            ||(character>='a'&&character<='z')||(character>='0'&&character<='9');
    };
    std::string display;
    std::size_t start=0;
    for(auto at=value.find("ell");at!=std::string_view::npos;at=value.find("ell",at+3)) {
        if (at>0&&(wordCharacter(value[at-1])||value[at-1]=='\\')) continue;
        const auto end=at+3;
        if (end<value.size()&&wordCharacter(value[end])) continue;
        display.append(value.substr(start,at-start));
        display+="\xE2\x84\x93";
        start=end;
    }
    display.append(value.substr(start));
    return display;
}
inline std::string plotDisplayAlgebraId(std::string_view value) {
    return value=="A_gamma_v1"?"A\xE1\xB5\xA7":std::string(value);
}
struct FigureExportOptions {
    double widthCm=0,heightCm=0;int dpi=150;
    bool overwrite=false;int subplot=0;
    bool compactLayout=false;
};
}
