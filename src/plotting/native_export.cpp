#include "native_export.hpp"
#include "axis_ticks.hpp"
#include "compact_subplot_layout.hpp"
#include "plot_template.hpp"
#include "vector_export.hpp"
#include "field_animation.hpp"
#include "graph_view.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <limits>
#include <numeric>
#include <set>
#include <string_view>
#include <nlohmann/json.hpp>
#include <zlib.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace penta::plotting {
namespace {
using Point=std::array<double,3>;
using Color=std::array<double,3>;
constexpr double pi=3.14159265358979323846;
struct Bounds {int left,top,right,bottom;};
struct Image {
    const PngOptions& options;std::vector<unsigned char> rgb;std::vector<float> depth;std::uint64_t operations=0;std::vector<VectorCommand>* commands=nullptr;std::string fontFamily="sans";
    explicit Image(const PngOptions& o,std::vector<VectorCommand>* capture=nullptr,bool depthTestedGeometry=false)
        :options(o),rgb(capture&&!depthTestedGeometry?0:static_cast<std::size_t>(o.width)*o.height*3,255),
        depth(capture&&!depthTestedGeometry?0:static_cast<std::size_t>(o.width)*o.height,-std::numeric_limits<float>::infinity()),commands(capture){}
    bool captureGeometry()const{return commands&&rgb.empty();}
    void circle(Point point,int radius,Color color,Bounds clip) {
        if(point[0]<clip.left-radius-1 || point[0]>clip.right+radius+1 ||
           point[1]<clip.top-radius-1 || point[1]>clip.bottom+radius+1)return;
        if(captureGeometry()){
            VectorCommand item;
            item.data.kind=3;item.data.x[0]=point[0];item.data.y[0]=point[1];item.data.width=radius;
            std::copy(color.begin(),color.end(),item.data.color);
            item.data.clip[0]=clip.left;item.data.clip[1]=clip.top;
            item.data.clip[2]=clip.right;item.data.clip[3]=clip.bottom;
            commands->push_back(std::move(item));
            return;
        }
        const int cx=static_cast<int>(std::lround(point[0])),cy=static_cast<int>(std::lround(point[1]));
        // Match the z-buffer precision so concentric disks at the same depth can overpaint.
        const float z=static_cast<float>(point[2]+.001);
        for(int y=std::max(-radius,clip.top-cy);y<=std::min(radius,clip.bottom-cy);++y){
            for(int x=std::max(-radius,clip.left-cx);x<=std::min(radius,clip.right-cx);++x){
                if(x*x+y*y<=radius*radius)pixel(cx+x,cy+y,color,z,true);
            }
        }
    }
    void check(std::uint64_t n=1){if(options.cancellation&&options.cancellation->load(std::memory_order_relaxed))throw ExportError("Native PNG export cancelled.");if(n>options.maximumRasterOperations-std::min(operations,options.maximumRasterOperations))throw ExportError("Native PNG raster work budget exceeded.");operations+=n;}
    void pixel(int x,int y,Color c,double z=0,bool testDepth=false){if(captureGeometry())return;if(x<0||y<0||x>=options.width||y>=options.height)return;const auto at=static_cast<std::size_t>(y)*options.width+x;if(testDepth&&z<depth[at])return;if(testDepth)depth[at]=static_cast<float>(z);for(std::size_t k=0;k<3;++k)rgb[3*at+k]=static_cast<unsigned char>(std::lround(std::clamp(c[k],0.,1.)*255));}
    void line(Point a,Point b,const Color& c,double width,const std::string& style,Bounds clip,bool testDepth=false){
        double first=0,last=1;const double dx=b[0]-a[0],dy=b[1]-a[1];
        auto bound=[&](double p,double q){if(p==0)return q>=0;const double ratio=q/p;if(p<0){if(ratio>last)return false;first=std::max(first,ratio);}else{if(ratio<first)return false;last=std::min(last,ratio);}return true;};
        if(!bound(-dx,a[0]-clip.left)||!bound(dx,clip.right-a[0])||!bound(-dy,a[1]-clip.top)||!bound(dy,clip.bottom-a[1]))return;
        Point begin{},end{};for(std::size_t k=0;k<3;++k){begin[k]=a[k]+first*(b[k]-a[k]);end[k]=a[k]+last*(b[k]-a[k]);}
        if(captureGeometry()){check(1);VectorCommand item;item.data.kind=0;item.data.width=width;item.data.style=style=="dash"?1u:style=="dot"?2u:style=="dashdot"?3u:0u;item.data.x[0]=begin[0];item.data.y[0]=begin[1];item.data.x[1]=end[0];item.data.y[1]=end[1];std::copy(c.begin(),c.end(),item.data.color);item.data.clip[0]=clip.left;item.data.clip[1]=clip.top;item.data.clip[2]=clip.right;item.data.clip[3]=clip.bottom;commands->push_back(std::move(item));return;}
        const int steps=std::max(1,static_cast<int>(std::ceil(std::max(std::abs(end[0]-begin[0]),std::abs(end[1]-begin[1])))));
        const int radius=std::clamp(static_cast<int>(std::floor(width*.5)),0,20);check(static_cast<std::uint64_t>(steps+1)*(2*radius+1)*(2*radius+1));
        for(int i=0;i<=steps;++i){if((i&255)==0&&options.cancellation&&options.cancellation->load())throw ExportError("Native PNG export cancelled.");bool draw=true;
            if(style=="dash")draw=i%16<10;else if(style=="dot")draw=i%7<2;else if(style=="dashdot")draw=i%24<12||(i%24>=17&&i%24<19);if(!draw)continue;
            const double t=static_cast<double>(i)/steps;const int x=static_cast<int>(std::lround(begin[0]+t*(end[0]-begin[0]))),y=static_cast<int>(std::lround(begin[1]+t*(end[1]-begin[1])));const double z=begin[2]+t*(end[2]-begin[2]);
            for(int oy=-radius;oy<=radius;++oy)for(int ox=-radius;ox<=radius;++ox)if(x+ox>=clip.left&&x+ox<=clip.right&&y+oy>=clip.top&&y+oy<=clip.bottom)pixel(x+ox,y+oy,c,z,testDepth);
        }
    }
};
char32_t nextBitmapGlyph(std::string_view text,std::size_t& offset) {
    const auto leading=static_cast<unsigned char>(text[offset++]);
    if (leading==0xe2 && text.substr(offset,2)=="\x84\x93") {
        offset+=2;
        return U'\u2113';
    }
    if (leading==0xe1 && text.substr(offset,2)=="\xb5\xa7") {
        offset+=2;
        return U'\u1d67';
    }
    if (leading==0xce && offset<text.size()) {
        const auto following=static_cast<unsigned char>(text[offset]);
        if (following==0xb3 || following==0xb7 || following==0xbb) {
            ++offset;
            return static_cast<char32_t>(0x380+(following&0x3f));
        }
    }
    return leading;
}
std::size_t bitmapPrefixBytes(std::string_view text,std::size_t glyphLimit) {
    std::size_t offset=0;
    for (std::size_t glyphs=0;glyphs<glyphLimit && offset<text.size();++glyphs)
        (void)nextBitmapGlyph(text,offset);
    return offset;
}
std::array<unsigned char,7> glyph(char32_t input,bool timeAxis) {
    if (input==U'\u2113') return {6,9,10,12,24,10,4};
    if (input==U'\u1d67') return {0,0,0,21,10,4,8};
    if (input==U'\u03b3') return {0,25,21,21,10,4,8};
    if (input==U'\u03b7') return {0,22,25,17,17,1,1};
    if (input==U'\u03bb') return {8,4,4,10,10,17,17};
    if (timeAxis && input==U't') return {8,8,30,8,8,9,6};
    if (timeAxis && input==U's') return {0,0,14,16,14,1,30};
    const char c=input>127?'?':input>=U'a'&&input<=U'z'?static_cast<char>(input-U'a'+'A'):static_cast<char>(input);
    static const std::map<char,std::array<unsigned char,7>> shapes{
        {'A',{14,17,17,31,17,17,17}},{'B',{30,17,17,30,17,17,30}},{'C',{14,17,16,16,16,17,14}},{'D',{30,17,17,17,17,17,30}},
        {'E',{31,16,16,30,16,16,31}},{'F',{31,16,16,30,16,16,16}},{'G',{14,17,16,23,17,17,15}},{'H',{17,17,17,31,17,17,17}},
        {'I',{14,4,4,4,4,4,14}},{'J',{7,2,2,2,18,18,12}},{'K',{17,18,20,24,20,18,17}},{'L',{16,16,16,16,16,16,31}},
        {'M',{17,27,21,21,17,17,17}},{'N',{17,25,21,19,17,17,17}},{'O',{14,17,17,17,17,17,14}},{'P',{30,17,17,30,16,16,16}},
        {'Q',{14,17,17,17,21,18,13}},{'R',{30,17,17,30,20,18,17}},{'S',{15,16,16,14,1,1,30}},{'T',{31,4,4,4,4,4,4}},
        {'U',{17,17,17,17,17,17,14}},{'V',{17,17,17,17,17,10,4}},{'W',{17,17,17,21,21,21,10}},{'X',{17,17,10,4,10,17,17}},
        {'Y',{17,17,10,4,4,4,4}},{'Z',{31,1,2,4,8,16,31}},{'0',{14,17,19,21,25,17,14}},{'1',{4,12,4,4,4,4,14}},
        {'2',{14,17,1,2,4,8,31}},{'3',{30,1,1,14,1,1,30}},{'4',{2,6,10,18,31,2,2}},{'5',{31,16,16,30,1,1,30}},
        {'6',{14,16,16,30,17,17,14}},{'7',{31,1,2,4,8,8,8}},{'8',{14,17,17,14,17,17,14}},{'9',{14,17,17,15,1,1,14}},
        {' ',{0,0,0,0,0,0,0}},{'.',{0,0,0,0,0,12,12}},{',',{0,0,0,0,4,4,8}},{'-',{0,0,0,31,0,0,0}},{'+',{0,4,4,31,4,4,0}},
        {'=',{0,0,31,0,31,0,0}},{'/',{1,2,2,4,8,8,16}},{':',{0,12,12,0,12,12,0}},{';',{0,12,12,0,4,4,8}},{'_', {0,0,0,0,0,0,31}},
        {'(',{2,4,8,8,8,4,2}},{')',{8,4,2,2,2,4,8}},{'[',{14,8,8,8,8,8,14}},{']',{14,2,2,2,2,2,14}},
        {'<',{2,4,8,16,8,4,2}},{'>',{8,4,2,1,2,4,8}},{'*',{0,21,14,31,14,21,0}},{'|',{4,4,4,4,4,4,4}},
        {'?',{14,17,1,2,4,0,4}},{'!',{4,4,4,4,4,0,4}},{'\\',{16,8,8,4,2,2,1}},{'$',{4,15,20,14,5,30,4}},
        {'^',{4,10,17,0,0,0,0}},{'%',{25,26,2,4,8,11,19}},{'"',{10,10,10,0,0,0,0}},{'\'',{4,4,8,0,0,0,0}}
    };
    const auto found=shapes.find(c);return found==shapes.end()?shapes.at('?'):found->second;
}
std::string bitmapMathText(std::string_view source,bool stripMathMarkup) {
    const auto isLetter=[](char c) { return (c>='a'&&c<='z') || (c>='A'&&c<='Z'); };
    std::string plain;
    plain.reserve(source.size());
    for (std::size_t offset=0;offset<source.size();) {
        const auto character=source[offset++];
        if (character!='\\') {
            if (!stripMathMarkup || character!='$') plain+=character;
            continue;
        }
        const auto begin=offset;
        if (offset<source.size() && source[offset]=='\\') ++offset;
        else while (offset<source.size() && isLetter(source[offset])) ++offset;
        const auto word=source.substr(begin,offset-begin);
        if (word=="gamma") plain+="\xCE\xB3";
        else if (word=="eta") plain+="\xCE\xB7";
        else if (word=="lambda") plain+="\xCE\xBB";
        else if (word=="ell") plain+="\xE2\x84\x93";
        else plain.append(source.substr(begin-1,offset-begin+1));
    }
    return plain;
}
void text(Image& image,int x,int y,const std::string& value,int scale,int maximumWidth,Color color={.12,.12,.12},bool latex=false,bool centered=false){
    if(maximumWidth<=0)return;
    if(image.commands){image.check(1);VectorCommand item;item.data.kind=2;item.data.x[0]=x;item.data.y[0]=y;item.data.width=maximumWidth;item.data.height=9*scale+8;item.data.x[1]=centered?1:0;item.data.font_family=image.fontFamily=="serif"?1u:image.fontFamily=="mono"?2u:0u;item.data.latex=latex;std::copy(color.begin(),color.end(),item.data.color);item.data.clip[0]=0;item.data.clip[1]=0;item.data.clip[2]=image.options.width;item.data.clip[3]=image.options.height;item.text=latex?value:runtime::plotDisplayText(value);image.commands->push_back(std::move(item));return;}
    const auto label=latex?bitmapMathText(value,true):runtime::plotDisplayText(value);
    const auto columns=static_cast<std::size_t>(maximumWidth/(6*scale));
    const bool timeAxis=label=="t(s)" || label=="T(s)";
    std::size_t offset=0;
    for(std::size_t index=0;index<columns && offset<label.size();++index) {
        image.check(35*scale*scale);
        const auto bitmap=glyph(nextBitmapGlyph(label,offset),timeAxis);
        for(int row=0;row<7;++row)for(int col=0;col<5;++col)if(bitmap[static_cast<std::size_t>(row)]&(1<<(4-col)))for(int dy=0;dy<scale;++dy)for(int dx=0;dx<scale;++dx)
            image.pixel(x+static_cast<int>(index)*6*scale+col*scale+dx,y+row*scale+dy,color);
    }
}
// Text commands are rendered with the same font family and math engine as the
// live figure. The native fallback never emits these commands.
void movieText(Image& image,Bounds box,int x,int y,const std::string& value,int width,int height,
               double pointSize,bool latex=false,bool centered=false,double rotation=0){
    if(value.empty()||width<=0||height<=0)return;
    image.check();
    VectorCommand item;
    item.data.kind=2;
    item.data.x[0]=x;
    item.data.x[1]=centered?1:0;
    item.data.x[2]=pointSize;
    item.data.y[0]=y;
    item.data.y[2]=rotation;
    item.data.width=width;
    item.data.height=height;
    item.data.font_family=image.fontFamily=="serif"?1u:image.fontFamily=="mono"?2u:0u;
    item.data.latex=latex;
    std::fill_n(item.data.color,3,.12);
    item.data.clip[0]=box.left;
    item.data.clip[1]=box.top;
    item.data.clip[2]=box.right;
    item.data.clip[3]=box.bottom;
    item.text=latex?value:runtime::plotDisplayText(value);
    image.commands->push_back(std::move(item));
}
std::vector<std::string> textLines(const std::string& value,int width,int scale,std::size_t maximumLines){
    const auto columns=static_cast<std::size_t>(std::max(1,width/(6*scale)));std::vector<std::string> result;std::size_t offset=0;
    const std::string_view text(value);
    while(offset<value.size() && result.size()<maximumLines) {
        const auto remaining=text.substr(offset);
        auto count=bitmapPrefixBytes(remaining,columns);
        if(count<remaining.size()) {
            const auto space=value.rfind(' ',offset+count);
            if(space!=std::string::npos && space>offset)count=space-offset;
        }
        auto line=value.substr(offset,count);
        offset+=count;
        while(offset<value.size() && value[offset]==' ')++offset;
        if(result.size()+1==maximumLines && offset<value.size()) {
            if(line.size()>3)line.resize(bitmapPrefixBytes(line,columns>3?columns-3:0));
            line+="...";
        }
        result.push_back(std::move(line));
    }
    return result;
}
Color fieldColor(double value,double low,double high){const double t=high>low?static_cast<double>(std::clamp((static_cast<long double>(value)-low)/(static_cast<long double>(high)-low),0.L,1.L)):0;return {std::clamp(1.5-std::abs(4*t-3),0.,1.),std::clamp(1.5-std::abs(4*t-2),0.,1.),std::clamp(1.5-std::abs(4*t-1),0.,1.)};}
void triangle(Image& image,Point a,Point b,Point c,Color color,Bounds clip,double elementWidth=0){
    if(image.captureGeometry()){image.check(1);VectorCommand item;item.data.kind=1;item.data.x[0]=a[0];item.data.y[0]=a[1];item.data.x[1]=b[0];item.data.y[1]=b[1];item.data.x[2]=c[0];item.data.y[2]=c[1];std::copy(color.begin(),color.end(),item.data.color);item.data.clip[0]=clip.left;item.data.clip[1]=clip.top;item.data.clip[2]=clip.right;item.data.clip[3]=clip.bottom;image.commands->push_back(std::move(item));return;}

    const double area=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);if(!std::isfinite(area)||std::abs(area)<1e-12)return;
    const int left=static_cast<int>(std::clamp(std::floor(std::min({a[0],b[0],c[0]})),static_cast<double>(clip.left),static_cast<double>(clip.right)));
    const int right=static_cast<int>(std::clamp(std::ceil(std::max({a[0],b[0],c[0]})),static_cast<double>(clip.left),static_cast<double>(clip.right)));
    const int top=static_cast<int>(std::clamp(std::floor(std::min({a[1],b[1],c[1]})),static_cast<double>(clip.top),static_cast<double>(clip.bottom)));
    const int bottom=static_cast<int>(std::clamp(std::ceil(std::max({a[1],b[1],c[1]})),static_cast<double>(clip.top),static_cast<double>(clip.bottom)));
    // Draw element edges within the projected triangle. Independent line
    // rasterisation would flicker at coincident depths or expose hidden edges.
    const auto threshold=[&](const Point& start,const Point& end) {
        return elementWidth>0?.5*elementWidth*std::hypot(end[0]-start[0],end[1]-start[1])/std::abs(area):0.;
    };
    const auto du=threshold(b,c),dv=threshold(c,a),dw=threshold(a,b);
    constexpr Color edge{22./255,57./255,79./255};
    for(int y=top;y<=bottom;++y) {
        image.check(static_cast<std::uint64_t>(right-left+1));
        for(int x=left;x<=right;++x) {
            const double p=x+.5,q=y+.5;
            const double u=((b[0]-p)*(c[1]-q)-(b[1]-q)*(c[0]-p))/area,
                         v=((c[0]-p)*(a[1]-q)-(c[1]-q)*(a[0]-p))/area,w=1-u-v;
            if(u>=0&&v>=0&&w>=0) {
                const bool stroke=elementWidth>0 && (u<=du || v<=dv || w<=dw);
                image.pixel(x,y,stroke?edge:color,u*a[2]+v*b[2]+w*c[2],true);
            }
        }
    }
}
std::string number(double x){char out[64];std::snprintf(out,sizeof(out),"%.5g",x);return out;}
std::vector<std::pair<double,std::string>> axisTicks(long double low,long double high){
    std::vector<std::pair<double,std::string>> ticks;
    for(const auto tick:majorAxisTicks(low,high)) ticks.emplace_back(tick,number(tick));
    return ticks;
}
void panel(Image& image,const NativePanel& p,Bounds box){
    image.fontFamily=p.style.fontFamily;runtime::validatePlotStyle(p.style);if(p.dimensions!=2&&p.dimensions!=3)throw ExportError("Native PNG plots require 2D or 3D coordinates.");
    if(!std::isfinite(p.cameraAzimuth)||!std::isfinite(p.cameraElevation))throw ExportError("Native PNG camera angles must be finite.");
    const bool styledMovie=image.options.movieFigureStyle&&image.commands;
    const bool mathematical=styledMovie||image.options.mathTypography;
    const int tileWidth=box.right-box.left,tileHeight=box.bottom-box.top;
    // A narrow export tile scales the live figure's point sizes as a group.
    const double typeScale=std::min({1.0,tileWidth/300.0,tileHeight/230.0});
    const double bodyPoints=p.style.fontSize*typeScale;
    const double legendPoints=p.style.legendFontSize.value_or(p.style.fontSize)*typeScale;
    const double axisPoints=(p.style.fontSize+2)*typeScale;
    const double titlePoints=(p.style.fontSize+5)*typeScale;
    const int bodyHeight=std::max(9, static_cast<int>(std::ceil(bodyPoints*1.7)));
    const int legendHeight=std::max(9,static_cast<int>(std::ceil(legendPoints*1.7)));
    const int axisHeight=std::max(9, static_cast<int>(std::ceil(axisPoints*1.7)));
    const int titleHeight=std::max(12, static_cast<int>(std::ceil(titlePoints*1.7)));
    const bool scalarMesh=p.mesh&&!p.mesh->scalars.empty();
    const bool customColorMap=scalarMesh&&!p.style.colorMap.empty();
    const bool colorBar=scalarMesh&&(styledMovie||customColorMap);
    const bool compact=mathematical&&(box.right-box.left<360||box.bottom-box.top<240);
    const int font=compact?1:std::clamp(static_cast<int>(std::lround(p.style.fontSize/8.0)),1,4);
    const int legendFont=p.style.legendFontSize?
        std::clamp(static_cast<int>(std::lround(legendPoints/8.0)),1,4):font;
    const int titleFont=font+(compact?0:1);
    const auto lineCount=p.vectors.size()+p.curves.size();
    const bool meshEntry=p.mesh&&!p.mesh->points.empty()&&p.mesh->scalars.empty()&&
        lineCount<p.style.legendLabels.size()&&!p.style.legendLabels[lineCount].empty();
    const int legendCount=p.style.legendVisible?static_cast<int>(std::min<std::size_t>(lineCount+meshEntry,12)):0;
    const int requestedColumns=std::min(static_cast<int>(p.style.legendColumns),legendCount);
    std::array<long double,3> low{{INFINITY,INFINITY,INFINITY}},high{{-INFINITY,-INFINITY,-INFINITY}};
    std::size_t points=0;auto include=[&](const Point& x){if(++points>image.options.maximumPoints)throw ExportError("Native PNG point budget exceeded.");for(int d=0;d<p.dimensions;++d){if(!std::isfinite(x[d]))throw ExportError("Native PNG coordinates must be finite.");low[d]=std::min(low[d],static_cast<long double>(x[d]));high[d]=std::max(high[d],static_cast<long double>(x[d]));}};
    if(!p.curveWidths.empty()&&p.curveWidths.size()!=p.curves.size())
        throw ExportError("Provide one line width for each trajectory curve.");
    for(double width:p.curveWidths)if(!std::isfinite(width)||width<.1||width>20.)
        throw ExportError("Trajectory curve widths must be finite and from 0.1 to 20 pixels.");
    const auto seriesWidth=[&](std::size_t index) {
        return index<p.vectors.size()||p.curveWidths.empty()?p.style.lineWidth:p.curveWidths[index-p.vectors.size()];
    };
    const auto legendLabel=[&](std::size_t index) {
        if(index==lineCount)return p.style.legendLabels[index];
        return index<p.vectors.size()?runtime::plotLegendLabel(p.style,index,p.vectors[index].label)
            :runtime::plotLegendLabel(p.style,index,p.curves[index-p.vectors.size()].label);
    };
    const auto drawLegendSample=[&](std::size_t index,double left,double right,double y,Bounds clip) {
        const auto color=runtime::plotColor(p.style,index);
        if(index==lineCount){
            const double center=(left+right)*.5;
            const double radius=(right-left)*.30;
            const Point a{center-radius,y,1},b{center,y-radius,1},c{center+radius,y,1},d{center,y+radius,1};
            triangle(image,a,b,c,color,clip);
            triangle(image,a,c,d,color,clip);
        }else image.line({left,y,0},{right,y,0},color,seriesWidth(index),p.style.lineStyle,clip);
    };
    const auto drawLegendBorder=[&](int left,int top,int width,int height,Bounds clip) {
        if(!p.style.legendBox)return;
        const int right=left+width,bottom=top+height;
        const Color border{.68,.68,.68},white{1,1,1};
        const Point a{double(left),double(top),1},b{double(right),double(top),1},
            c{double(right),double(bottom),1},d{double(left),double(bottom),1};
        triangle(image,a,b,c,white,clip);
        triangle(image,a,c,d,white,clip);
        image.line(a,b,border,1,"solid",clip);image.line(b,c,border,1,"solid",clip);
        image.line(c,d,border,1,"solid",clip);image.line(d,a,border,1,"solid",clip);
    };
    for(const auto& marker:p.particleMarkers){
        if(!std::isfinite(marker.radius)||marker.radius<1.||marker.radius>64.)
            throw ExportError("Particle marker radii must be finite and from 1 to 64 pixels.");
        for(double channel:marker.color)if(!std::isfinite(channel)||channel<0.||channel>1.)
            throw ExportError("Particle marker RGB channels must be finite and between 0 and 1.");
        include(marker.position);
    }
    for(const auto& curve:p.curves)for(const auto& point:curve.points)include(point);
    if(p.mesh){
        const auto& mesh=*p.mesh;
        if(mesh.triangles.size()>2000000||mesh.segments.size()>500000)throw ExportError("Native PNG mesh connectivity exceeds its budget.");
        if(!mesh.scalars.empty()&&mesh.scalars.size()!=mesh.points.size())throw ExportError("Mesh scalar/point counts differ.");
        for(const auto& face:mesh.triangles)for(const auto index:face)if(index>=mesh.points.size())throw ExportError("Native PNG triangle index is invalid.");
        for(const auto& edge:mesh.segments)for(const auto index:edge)if(index>=mesh.points.size())throw ExportError("Native PNG segment index is invalid.");
        for(const auto& point:mesh.points)include(point);
        for(double x:mesh.scalars)if(!std::isfinite(x))throw ExportError("Native PNG scalar values must be finite.");
    }
    if(p.basisLabels.size()>64)throw ExportError("Native algebra projection basis exceeds64 coordinates.");
    for(const auto& label:p.basisLabels)if(label.empty()||label.size()>256)throw ExportError("Native algebra basis labels require1..256 bytes.");
    auto endpoint=[&](const runtime::PlotVector& v){Point result{};const auto coefficients=v.allCoefficients();if(coefficients.empty()||coefficients.size()>64||(!p.basisLabels.empty()&&coefficients.size()!=p.basisLabels.size()))throw ExportError("Native algebra vectors must retain every declared basis coefficient.");for(int d=0;d<p.dimensions;++d){if(p.axes[d]<0||static_cast<std::size_t>(p.axes[d])>=coefficients.size())throw ExportError("Native vector projection axis is outside the retained algebra basis.");for(int previous=0;previous<d;++previous)if(p.axes[d]==p.axes[previous])throw ExportError("Native algebra projection axes must be distinct.");result[d]=v.coefficient(static_cast<std::size_t>(p.axes[d]));}return result;};
    if(!p.vectors.empty())include({0,0,0});
    for(const auto& v:p.vectors){for(double x:v.allCoefficients())if(!std::isfinite(x))throw ExportError("All original algebra vector coefficients must be finite.");include(endpoint(v));}
    std::vector<GraphSegment> graphLines;
    if(p.graph){validateGraphView(*p.graph);graphLines=graphSegments(*p.graph);for(const auto& point:p.graph->positions)include(point);for(const auto& edge:graphLines){include(edge.first);include(edge.last);}}
    if(points==0)return;
    double colorLow=0,colorHigh=1;
    if(scalarMesh){
        const auto [lo,hi]=std::minmax_element(p.mesh->scalars.begin(),p.mesh->scalars.end());
        colorLow=p.style.colorLimits?p.style.colorLimits->lower:*lo;
        colorHigh=p.style.colorLimits?p.style.colorLimits->upper:*hi;
    }
    std::array<long double,3> center{},units{{1,1,1}};long double common=0;
    for(int d=0;d<p.dimensions;++d){
        if(const auto bounds=p.style.limits[static_cast<std::size_t>(d)]){
            low[d]=bounds->lower;
            high[d]=bounds->upper;
        }
        center[d]=low[d]*.5L+high[d]*.5L;
        units[d]=high[d]*.5L-low[d]*.5L;
        if(units[d]==0){
            const long double maximum=std::numeric_limits<double>::max();
            const auto padding=std::max(1.L,std::abs(center[d])*.1L);
            low[d]=std::max(-maximum,center[d]-padding);
            high[d]=std::min(maximum,center[d]+padding);
            center[d]=low[d]*.5L+high[d]*.5L;
            units[d]=high[d]*.5L-low[d]*.5L;
        }
        common=std::max(common,units[d]);
    }
    const bool equal=p.style.equalUnits||p.axes[0]>=0;
    if(equal)for(int d=0;d<p.dimensions;++d)units[d]=common;
    const std::array<std::vector<std::pair<double,std::string>>,3> tickText{
        axisTicks(low[0],high[0]),axisTicks(low[1],high[1]),
        p.dimensions==3?axisTicks(low[2],high[2]):std::vector<std::pair<double,std::string>>{}};
    std::size_t widestY=1,widestX=1;for(const auto& [value,label]:tickText[1]){(void)value;widestY=std::max(widestY,label.size());}for(const auto& [value,label]:tickText[0]){(void)value;widestX=std::max(widestX,label.size());}
    int yTickFont=font;while(yTickFont>1&&static_cast<int>(widestY)*6*yTickFont>(box.right-box.left)*.4)--yTickFont;
    const int margin=std::max(35,static_cast<int>(widestY)*6*yTickFont+12);
    const int contextFont=image.commands&&!mathematical?font:std::max(1,font-1);
    const int textWidth=box.right-box.left-16;
    const int textPadding=image.commands?8:0;
    const auto whole=[&](const std::string& value,int size,std::size_t lines,bool latex=false) {
        if(image.commands) return value.empty()?std::vector<std::string>{}:std::vector<std::string>{value};
        if(latex) return textLines(bitmapMathText(value,true),textWidth,size,lines);
        return textLines(runtime::plotDisplayText(value),textWidth,size,lines);
    };
    const auto contextLines=whole(compact||!p.style.contextVisible?"":p.context,contextFont,3);
    const auto captionLines=whole(compact?"":p.caption,contextFont,2,p.latex[4]);
    const auto titleLines=whole(p.title,titleFont,compact?1:2,p.latex[0]);
    const int footer=static_cast<int>(contextLines.size()+captionLines.size())*(9*contextFont+textPadding)+(compact?0:6);
    const int titleBand=static_cast<int>(std::max<std::size_t>(1,titleLines.size()))*(9*titleFont+textPadding);
    const auto& legendLocation=p.style.legendLocation;
    const bool positioned=legendCount&&p.style.legendPosition.has_value();
    const bool eastOutside=legendCount&&!positioned&&legendLocation=="eastoutside";
    const bool legendBelow=styledMovie&&legendCount&&!positioned&&(legendLocation=="outside"
        ||(legendLocation=="auto"&&p.dimensions==2&&p.axes[0]<0));
    const bool legendInHeader=mathematical&&legendCount&&!positioned&&!eastOutside&&
        (!requestedColumns||legendLocation=="auto"||legendLocation=="outside");
    const int headerRows=legendInHeader?(requestedColumns?(legendCount+requestedColumns-1)/requestedColumns:1):0;
    const int legendBand=headerRows*(9*legendFont+textPadding)+(headerRows&&!compact?4:0);
    const bool compactTitle=p.style.titleNearAxes&&p.dimensions==2&&!p.title.empty();
    const int headingGap=compactTitle?std::max(6,3*font):compact?10:18*font;
    const int axisFoot=compact?(image.commands?33:20):(image.commands?40:24)*font;
    const int styledRows=requestedColumns?std::min(std::max(1,(tileHeight/3)/legendHeight),
        (legendCount+requestedColumns-1)/requestedColumns):std::min(legendCount,std::max(1,(tileHeight/5)/legendHeight));
    const int colorMargin=std::clamp(tileWidth/6,37,95);
    const int colorBarWidth=std::max(6,tileWidth/38);
    int customColorMargin=0;
    if(customColorMap){
        std::size_t widestColorLabel=0;
        for(int i=0;i<=4;++i)
            widestColorLabel=std::max(widestColorLabel,number(std::lerp(colorLow,colorHigh,i/4.0)).size());
        const int glyphWidth=image.commands?static_cast<int>(std::ceil(bodyPoints)):6;
        customColorMargin=14+colorBarWidth+glyphWidth*static_cast<int>(widestColorLabel);
    }
    const int leftMargin=std::clamp(axisHeight+static_cast<int>(std::ceil(widestY*bodyPoints*.95))+10,24,
        std::max(24,tileWidth/3));
    const int styledFooter=(compact?0:static_cast<int>(captionLines.size()+contextLines.size())*bodyHeight)
        +(legendBelow?styledRows*legendHeight+4:0);
    const Bounds dataArea=styledMovie
        ? Bounds{box.left+(p.dimensions==2?leftMargin:12),box.top+titleHeight+11,
            box.right-(colorBar?std::max(colorMargin,customColorMargin):12),
            box.bottom-styledFooter-(p.dimensions==2?axisHeight+bodyHeight+8:12)}
        : Bounds{box.left+margin,box.top+titleBand+legendBand+headingGap,
            box.right-std::max(18*font,customColorMargin),box.bottom-axisFoot-footer};
    const int legendTextWidth=[&]{
        std::size_t widest=0;
        for(int index=0;index<legendCount;++index)widest=std::max(widest,legendLabel(static_cast<std::size_t>(index)).size());
        return static_cast<int>(widest);
    }();
    constexpr int eastGap=8;
    const int eastBudget=std::min(tileWidth*2/5,dataArea.right-dataArea.left-38-eastGap);
    const int minEastCell=styledMovie?38:32*legendFont;
    const int eastColumns=eastOutside&&eastBudget>=minEastCell
        ?std::min(std::max(1,requestedColumns),eastBudget/minEastCell):0;
    const int eastPreferred=styledMovie?static_cast<int>(std::ceil(legendTextWidth*legendPoints*.65))+28
        :(legendTextWidth*6+24)*legendFont;
    const int eastCell=eastColumns?std::min(eastBudget/eastColumns,std::max(eastPreferred,minEastCell)):0;
    Bounds area=dataArea;
    if(eastColumns)area.right-=eastColumns*eastCell+eastGap;
    if(area.right-area.left<30||area.bottom-area.top<30)throw ExportError("Native PNG tile is too small for complete numerical labels.");
    const auto legendAnchor=[&](int width,int height){
        const auto& anchor=*p.style.legendPosition;
        const auto x=std::lround(std::lerp(double(area.left),double(area.right),anchor[0])-.5*width);
        const auto y=std::lround(std::lerp(double(area.bottom),double(area.top),anchor[1])-.5*height);
        return std::pair{
            std::clamp(static_cast<int>(x),area.left,std::max(area.left,area.right-width)),
            std::clamp(static_cast<int>(y),area.top,std::max(area.top,area.bottom-height))};
    };
    int xTickFont=font;while(xTickFont>1&&static_cast<int>(widestX)*6*xTickFont>(area.right-area.left)/4)--xTickFont;
    const double az=p.cameraAzimuth*pi/180,el=p.cameraElevation*pi/180;
    const double width=area.right-area.left,height=area.bottom-area.top,uniform=std::min(width,height);
    const bool cad=p.mesh && p.mesh->elementEdges;
    double cadScale=uniform*.28;
    if(cad && equal) {
        // Fit the projected bounding box in physical units. Leave the camera
        // zoom and focus free for manual adjustments after the initial fit.
        const double roll=p.cameraRoll*pi/180;
        double halfWidth=0,halfHeight=0;
        for(int i=0;i<8;++i) {
            const auto extent=[&](int d) { return double((high[d]-low[d])/(2*common))*(i&(1<<d)?1:-1); };
            double u=extent(0),v=extent(1);
            if(p.dimensions==3) {
                const double h=std::cos(az)*u+std::sin(az)*v;
                const double s=-std::sin(az)*u+std::cos(az)*v;
                const double t=-std::sin(el)*s+std::cos(el)*extent(2);
                u=std::cos(roll)*h-std::sin(roll)*t;
                v=std::sin(roll)*h+std::cos(roll)*t;
            }
            halfWidth=std::max(halfWidth,std::abs(u));
            halfHeight=std::max(halfHeight,std::abs(v));
        }
        cadScale=(p.dimensions==3?.41:.46)*std::min(width/std::max(halfWidth,1e-10),height/std::max(halfHeight,1e-10));
    }
    auto project=[&](const Point& x){double a[3]{};for(int d=0;d<p.dimensions;++d)a[d]=static_cast<double>(std::clamp((static_cast<long double>(x[d])-center[d])/units[d],-1e10L,1e10L));double u=a[0],v=a[1],z=0;if(p.dimensions==3){
        for(std::size_t axis=0;axis<3;++axis)a[axis]-=p.cameraFocus[axis];
        const double side=-std::sin(az)*a[0]+std::cos(az)*a[1];
        const double horizontal=std::cos(az)*a[0]+std::sin(az)*a[1];
        const double vertical=-std::sin(el)*side+std::cos(el)*a[2];
        const double roll=p.cameraRoll*pi/180;
        u=p.cameraZoom*(std::cos(roll)*horizontal-std::sin(roll)*vertical);
        v=p.cameraZoom*(std::sin(roll)*horizontal+std::cos(roll)*vertical);
        z=std::cos(el)*side+std::sin(el)*a[2];
    }
    const bool fit=(cad&&equal)||p.dimensions==3;
    const double sx=fit?cadScale:(equal?uniform:width)*.45,sy=fit?cadScale:(equal?uniform:height)*.45;return Point{area.left+width*.5+u*sx,area.top+height*.5-v*sy,z};};
    auto line=[&](const Point& a,const Point& b,Color color,double weight=1,const std::string& style="solid",bool depth=false){image.line(project(a),project(b),color,weight,style,area,depth);};
    constexpr Color gridColor{.83,.86,.89};
    Point boxLow{},boxHigh{},rear{},front{};
    for(int dimension=0;dimension<p.dimensions;++dimension){
        boxLow[dimension]=static_cast<double>(low[dimension]);
        boxHigh[dimension]=static_cast<double>(high[dimension]);
    }
    if(p.dimensions==3){
        // A larger projected depth is closer; attach each grid to the far face.
        const Point eye{-std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};
        for(int dimension=0;dimension<3;++dimension){
            const bool keepLower=rearGridSide(eye[dimension])<0;
            rear[dimension]=keepLower?boxLow[dimension]:boxHigh[dimension];
            front[dimension]=keepLower?boxHigh[dimension]:boxLow[dimension];
        }
    }
    if(p.style.gridVisible && p.dimensions==2){
        for(int axis=0;axis<2;++axis){
            for(const auto& tick:tickText[axis]){
                auto at=boxLow;
                at[axis]=tick.first;
                const auto pixel=project(at);
                const Point first=axis==0?Point{pixel[0],double(area.top),0}:Point{double(area.left),pixel[1],0};
                const Point last=axis==0?Point{pixel[0],double(area.bottom),0}:Point{double(area.right),pixel[1],0};
                image.line(first,last,gridColor,.8,"solid",area);
            }
        }
    }
    if(p.style.gridVisible && p.dimensions==3){
        for(int plane=0;plane<3;++plane){
            for(int direction:{1,2}){
                const int tickAxis=(plane+direction)%3;
                const int along=(plane+3-direction)%3;
                Point first=rear,last=rear;
                first[along]=boxLow[along];
                last[along]=boxHigh[along];
                const auto drawGridLine=[&](double value){
                    first[tickAxis]=last[tickAxis]=value;
                    line(first,last,gridColor,.8);
                };
                drawGridLine(boxLow[tickAxis]);
                for(const auto& tick:tickText[tickAxis])
                    if(tick.first>boxLow[tickAxis]&&tick.first<boxHigh[tickAxis]) drawGridLine(tick.first);
                drawGridLine(boxHigh[tickAxis]);
            }
        }
    }
    if(p.mesh){
        const auto& m=*p.mesh;
        const auto uniformColor=runtime::plotColor(p.style,p.vectors.size()+p.curves.size());
        const auto meshColor=[&](double value){
            if(!scalarMesh)return uniformColor;
            if(!customColorMap&&!styledMovie)return fieldColor(value,colorLow,colorHigh);
            if(colorHigh==colorLow)return customColorMap?runtime::plotScalarColor(p.style,.5):Color{0,0,1};
            const double ratio=static_cast<double>(std::clamp(
                (static_cast<long double>(value)-colorLow)/(static_cast<long double>(colorHigh)-colorLow),0.L,1.L));
            if(customColorMap)return runtime::plotScalarColor(p.style,ratio);
            // The live surface uses a blue-to-red HSV lookup table.
            const double hue=4*(1-ratio);
            return Color{std::clamp(std::abs(hue-3)-1,0.,1.),
                std::clamp(2-std::abs(hue-2),0.,1.),std::clamp(2-std::abs(hue-4),0.,1.)};
        };
        if(colorBar){
            const int top=area.top+(area.bottom-area.top)/4;
            const int height=std::max(2,(area.bottom-area.top)/2);
            const int left=area.right+8,right=left+colorBarWidth;
            for(int y=0;y<height;++y){
                const double t=1.0-static_cast<double>(y)/std::max(1,height-1);
                image.line({double(left),double(top+y),0},{double(right),double(top+y),0},
                    meshColor(std::lerp(colorLow,colorHigh,t)),1,"solid",box);
            }
            const bool constant=colorLow==colorHigh;
            const int intervals=constant?0:height>=bodyHeight*5?4:1;
            for(int tick=0;tick<=intervals;++tick){
                const double t=constant?.5:static_cast<double>(tick)/intervals;
                const int y=top+static_cast<int>(t*height);
                const auto label=number(std::lerp(colorHigh,colorLow,t));
                if(image.commands)movieText(image,box,right+4,y-bodyHeight/2,label,
                    box.right-right-6,bodyHeight,bodyPoints);
                else text(image,right+4,y-3,label,1,box.right-right-6);
            }
        }
        if(!m.points.empty()){
            std::vector<std::array<std::uint32_t,3>> ordered;std::span<const std::array<std::uint32_t,3>> faces(m.triangles);
            if(image.captureGeometry()&&p.dimensions==3){ordered=m.triangles;std::stable_sort(ordered.begin(),ordered.end(),[&](const auto& a,const auto& b){return project(m.points[a[0]])[2]+project(m.points[a[1]])[2]+project(m.points[a[2]])[2]<project(m.points[b[0]])[2]+project(m.points[b[1]])[2]+project(m.points[b[2]])[2];});faces=ordered;}
            for(const auto& face:faces){
                auto color=scalarMesh?meshColor(m.scalars[face[0]]/3+m.scalars[face[1]]/3+m.scalars[face[2]]/3):uniformColor;
                const auto a=project(m.points[face[0]]),b=project(m.points[face[1]]),c=project(m.points[face[2]]);
                if (m.elementEdges) {
                    double shade=1;
                    if(p.dimensions==3) {
                        const double sx=cadScale*p.cameraZoom;
                        const double x=(b[0]-a[0])/sx,y=(b[1]-a[1])/sx,z=b[2]-a[2];
                        const double u=(c[0]-a[0])/sx,v=(c[1]-a[1])/sx,w=c[2]-a[2];
                        const double nx=y*w-z*v,ny=z*u-x*w,nz=x*v-y*u;
                        const auto norm=std::hypot(nx,ny,nz);
                        if(norm>0) shade=.58+.42*std::abs(.25*nx+.35*ny+.9*nz)/norm;
                    }
                    for(auto& channel:color)channel=(.65+.35*channel)*shade;
                }
                triangle(image,a,b,c,color,area,m.elementEdges?std::max(1.,p.style.lineWidth*.65):0.);
            }
            for(const auto& edge:m.segments){
                const bool overlay=p.dimensions==2 && scalarMesh && !m.triangles.empty();
                const auto color=overlay?Color{.09,.14,.18}:
                    scalarMesh?meshColor(m.scalars[edge[0]]*.5+m.scalars[edge[1]]*.5):uniformColor;
                line(m.points[edge[0]],m.points[edge[1]],color,p.style.lineWidth,"solid",!overlay);
            }
        }
    }
    // Particle movies compose reference paths, older history and bright tails in that order.
    // They are time annotations on a projection: a reference crossing must not hide a tail.
    const bool depthTestCurves=p.particleMarkers.empty();
    for(std::size_t index=0;index<p.curves.size();++index){
        const auto& curve=p.curves[index];
        const auto series=index+p.vectors.size();
        const auto color=runtime::plotColor(p.style,series);
        for(std::size_t k=1;k<curve.points.size();++k)
            line(curve.points[k-1],curve.points[k],color,seriesWidth(series),p.style.lineStyle,depthTestCurves);
    }
    for(std::size_t index=0;index<p.vectors.size();++index){const auto color=runtime::plotColor(p.style,index);const auto end=endpoint(p.vectors[index]);line({0,0,0},end,color,p.style.lineWidth,"solid",true);const auto first=project({0,0,0}),last=project(end);const double dx=last[0]-first[0],dy=last[1]-first[1],length=std::hypot(dx,dy);if(length>1){const double head=std::clamp(length*.12,6.,18.);const Point a{last[0]-head*dx/length+head*.4*dy/length,last[1]-head*dy/length-head*.4*dx/length,last[2]+.001},b{last[0]-head*dx/length-head*.4*dy/length,last[1]-head*dy/length+head*.4*dx/length,last[2]+.001};triangle(image,last,a,b,color,area);}}
    if(p.graph){const auto& graph=*p.graph;const Color selected{.96,.56,.10},highlighted{.88,.12,.20},normal{.38,.40,.43};const std::set<std::uint32_t> selectedNodes(graph.selectedNodes.begin(),graph.selectedNodes.end()),highlightedNodes(graph.highlightedNodes.begin(),graph.highlightedNodes.end());
        for(int pass=0;pass<3;++pass)for(const auto& segment:graphLines){const int kind=segment.selected?2:segment.highlighted?1:0;if(kind==pass)line(segment.first,segment.last,kind==2?selected:kind==1?highlighted:normal,graph.edgeWidth+(kind?1.5:0),"solid",true);}
        for(std::size_t node=0;node<graph.positions.size();++node){image.check();const auto id=static_cast<std::uint32_t>(node+1);const auto at=project(graph.positions[node]);const bool active=selectedNodes.contains(id),path=highlightedNodes.contains(id);const auto color=active?selected:path?highlighted:runtime::plotColor(p.style,0);const int radius=std::max(2,static_cast<int>(std::lround(graph.nodeSize*.5)));image.check(static_cast<std::uint64_t>((2*radius+1)*(2*radius+1)));image.circle(at,radius,color,area);if(graph.nodeLabels){const auto label=graphNodeLabel(graph,id);const int x=std::clamp(static_cast<int>(at[0])+radius+3,area.left,std::max(area.left,area.right-static_cast<int>(label.size())*6*font));text(image,x,static_cast<int>(at[1])-radius-7*font,label,font,area.right-x);}}
        if(graph.edgeLabels){const auto anchors=graphEdgeAnchors(graph,graphLines);for(std::size_t edge=0;edge<graph.edges.size();++edge){const auto at=project(anchors[edge]);text(image,static_cast<int>(at[0])+3,static_cast<int>(at[1])+3,std::to_string(edge+1)+":"+number(graph.weights[edge]),std::max(1,font-1),100);}}
    }
    if(!p.particleMarkers.empty()){
        // The raster path uses its z-buffer; sorted depth also preserves overlap in vector output.
        struct ProjectedMarker { Point point; const ParticleMarker* marker; };
        std::vector<ProjectedMarker> visible;
        visible.reserve(p.particleMarkers.size());
        for(const auto& marker:p.particleMarkers)visible.push_back({project(marker.position),&marker});
        std::stable_sort(visible.begin(),visible.end(),[](const auto& a,const auto& b){return a.point[2]<b.point[2];});
        const Color white{1,1,1};
        for(const auto& item:visible){
            const auto& marker=*item.marker;
            const int radius=static_cast<int>(std::lround(marker.radius));
            const auto diameter=static_cast<std::uint64_t>(2*radius+1);
            image.check(3*diameter*diameter);
            if(radius>=3)image.circle(item.point,radius,white,area);
            image.circle(item.point,radius>=3?radius-1:radius,marker.color,area);
            if(radius>=5)image.circle(item.point,std::max(1,radius/4),white,area);
        }
    }
    auto axisLabel=[&](int axis){const auto& configured=axis==0?p.xLabel:axis==1?p.yLabel:p.zLabel;if(!configured.empty())return configured;const auto coefficient=p.axes[static_cast<std::size_t>(axis)];if(coefficient>=0){if(!p.basisLabels.empty()){if(static_cast<std::size_t>(coefficient)>=p.basisLabels.size())throw ExportError("Native projection label axis is outside its declared basis.");return p.basisLabels[static_cast<std::size_t>(coefficient)];}static const std::array<std::string,5> legacy{{"1","i","j","k","ell"}};if(coefficient<5)return legacy[static_cast<std::size_t>(coefficient)];return std::string("e")+std::to_string(coefficient);}return std::string(1,"xyz"[axis]);};
    const Color gray{.45,.45,.45};
    if(p.dimensions==2){image.line({double(area.left),double(area.bottom),0},{double(area.right),double(area.bottom),0},gray,1,"solid",area);image.line({double(area.left),double(area.top),0},{double(area.left),double(area.bottom),0},gray,1,"solid",area);
        for(int axis=0;axis<2;++axis)for(const auto& [value,label]:tickText[static_cast<std::size_t>(axis)]){Point at{static_cast<double>(center[0]),static_cast<double>(center[1]),0};at[axis]=value;const auto pixel=project(at);const int tickFont=axis==0?xTickFont:yTickFont,labelWidth=static_cast<int>(label.size())*6*tickFont;
            if(axis==0){
                const int tickX=static_cast<int>(pixel[0]);
                if(mathematical)image.line({double(tickX),double(area.bottom),0},{double(tickX),double(area.bottom+3),0},gray,1,"solid",box);
                const int width=labelWidth+(mathematical&&image.commands?8:0);
                const int x=std::clamp(tickX-width/2,box.left+2,std::max(box.left+2,box.right-width-2));
                if(styledMovie){
                    const int tickWidth=std::max(14,static_cast<int>(std::ceil(label.size()*bodyPoints*1.15))+3);
                    movieText(image,box,tickX-tickWidth/2,area.bottom+4,label,tickWidth,bodyHeight,bodyPoints,false,true);
                }else{
                    text(image,x,area.bottom+(compact?2:5*font),label,tickFont,width,{.12,.12,.12},false,mathematical);
                }
            } else {
                const int tickY=static_cast<int>(pixel[1]);
                if(mathematical)image.line({double(area.left-3),double(tickY),0},{double(area.left),double(tickY),0},gray,1,"solid",box);
                const int width=labelWidth+(mathematical&&image.commands?8:0);
                const int x=mathematical?std::max(box.left+2,area.left-width-6):area.left-width-8;
                if(styledMovie){
                    const int tickWidth=std::max(14,static_cast<int>(std::ceil(label.size()*bodyPoints*1.1))+3);
                    const int tickLeft=std::max(box.left+axisHeight,area.left-tickWidth-5);
                    movieText(image,box,tickLeft,tickY-bodyHeight/2,label,area.left-tickLeft-5,bodyHeight,bodyPoints,false,true);
                }else{
                    text(image,x,tickY-(image.commands?5*tickFont+4:3*tickFont),label,tickFont,width);
                }
            }
        }}
    else {
        const Point base{front[0],front[1],rear[2]};
        const Point leftCandidate{rear[0],front[1],rear[2]};
        const Point rightCandidate{front[0],rear[1],rear[2]};
        const Point vertical=project(leftCandidate)[0]<project(rightCandidate)[0]?leftCandidate:rightCandidate;
        const Point middle=project({static_cast<double>(center[0]),static_cast<double>(center[1]),static_cast<double>(center[2])});
        const int numericHeight=styledMovie?bodyHeight:7*font+textPadding;
        std::vector<Bounds> placedCadLabels;
        for(int axis=0;axis<3;++axis){
            Point first=axis==2?vertical:base,last=first;
            first[axis]=boxLow[axis];
            last[axis]=boxHigh[axis];
            const auto a=project(first),b=project(last);
            const double length=std::hypot(b[0]-a[0],b[1]-a[1]);
            if(length<2)continue;
            line(first,last,gray);
            const Point midpoint{(a[0]+b[0])*.5,(a[1]+b[1])*.5,(a[2]+b[2])*.5};
            Point outward{(a[1]-b[1])/length,(b[0]-a[0])/length,0};
            if((midpoint[0]-middle[0])*outward[0]+(midpoint[1]-middle[1])*outward[1]<0){
                outward[0]=-outward[0];
                outward[1]=-outward[1];
            }
            const auto towardsMargin=[&](Point from,double pixels){
                from[0]+=outward[0]*pixels;
                from[1]+=outward[1]*pixels;
                return from;
            };
            const auto placeLabel=[&](const Point& at,int width,int height){
                return std::pair{
                    std::clamp(static_cast<int>(std::lround(at[0]))-width/2,box.left+2,std::max(box.left+2,box.right-width-2)),
                    std::clamp(static_cast<int>(std::lround(at[1]))-height/2,box.top+2,std::max(box.top+2,box.bottom-height-2))};
            };
            std::optional<Point> previousLabel;
            double tickClearance=0;
            for(const auto& [value,label]:tickText[axis]){
                Point tick=first;
                tick[axis]=value;
                const auto at=project(tick);
                image.line(at,towardsMargin(at,4),gray,1,"solid",box);
                if(previousLabel&&std::hypot(at[0]-(*previousLabel)[0],at[1]-(*previousLabel)[1])<numericHeight+2)
                    continue;
                const int labelWidth=styledMovie?std::max(10,static_cast<int>(std::ceil(label.size()*bodyPoints*.85))+3):
                    static_cast<int>(label.size())*6*font+textPadding;
                const double clearance=std::abs(outward[0])*labelWidth*.5+std::abs(outward[1])*numericHeight*.5;
                tickClearance=std::max(tickClearance,6+2*clearance);
                const auto [x,y]=placeLabel(towardsMargin(at,6+clearance),labelWidth,numericHeight);
                if(cad) {
                    const auto overlaps=[&](const Bounds& other) {
                        return x<other.right+4 && x+labelWidth+4>other.left &&
                               y<other.bottom+3 && y+numericHeight+3>other.top;
                    };
                    if(std::any_of(placedCadLabels.begin(),placedCadLabels.end(),overlaps)) continue;
                    placedCadLabels.push_back({x,y,x+labelWidth,y+numericHeight});
                }
                if(styledMovie) movieText(image,box,x,y,label,labelWidth,numericHeight,bodyPoints,false,true);
                else text(image,x,y,label,font,labelWidth,{.12,.12,.12},false,true);
                previousLabel=at;
            }
            const int labelWidth=cad && !styledMovie
                ? std::min(125,static_cast<int>(axisLabel(axis).size())*6*font+textPadding)
                : std::clamp(tileWidth/5,26,125);
            const int labelHeight=styledMovie?axisHeight:7*font+textPadding;
            const auto label=axisLabel(axis);
            const bool vertical=styledMovie&&axis==2;
            const double textWidth=std::min<double>(labelWidth,std::max(8.,label.size()*axisPoints*.7));
            const double outwardExtent=(std::abs(outward[0])*(vertical?labelHeight:textWidth)
                +std::abs(outward[1])*(vertical?textWidth:labelHeight))*.5;
            const auto labelCenter=towardsMargin(midpoint,(styledMovie||cad)?tickClearance+(cad?6:4)+outwardExtent:
                10+numericHeight+labelHeight*.5);
            if(vertical) {
                const auto [x,y]=placeLabel(labelCenter,labelHeight,labelWidth);
                movieText(image,box,x,y+labelWidth,label,labelWidth,labelHeight,axisPoints,p.latex[3],true,-90);
            } else if(styledMovie) {
                const auto [x,y]=placeLabel(labelCenter,labelWidth,labelHeight);
                movieText(image,box,x,y,label,labelWidth,labelHeight,axisPoints,
                    p.latex[static_cast<std::size_t>(axis+1)],true);
            } else {
                const auto [x,y]=placeLabel(labelCenter,labelWidth,labelHeight);
                const int left=x+(image.commands?0:std::max(0,labelWidth-static_cast<int>(label.size())*6*font)/2);
                text(image,left,y,label,font,labelWidth-(left-x),{.12,.12,.12},p.latex[static_cast<std::size_t>(axis+1)],true);
            }
        }
    }
    if(styledMovie){
        const int titleTop=compactTitle?std::max(box.top+3,area.top-titleHeight-6):box.top+5;
        movieText(image,box,eastColumns?area.left:box.left+8,titleTop,p.title,eastColumns?area.right-area.left:textWidth,
            titleHeight,titlePoints,p.latex[0],true);
        if(p.dimensions==2){
            movieText(image,box,area.left,area.bottom+bodyHeight+7,axisLabel(0),
                area.right-area.left,axisHeight,axisPoints,p.latex[1],true);
            movieText(image,box,box.left+3,area.bottom,axisLabel(1),area.bottom-area.top,
                axisHeight,axisPoints,p.latex[2],true,-90);
        }
        int footerY=box.bottom-static_cast<int>(captionLines.size()+contextLines.size())*bodyHeight;
        for(const auto& label:captionLines){
            movieText(image,box,box.left+8,footerY,label,textWidth,bodyHeight,bodyPoints,p.latex[4]);
            footerY+=bodyHeight;
        }
        for(const auto& label:contextLines){
            movieText(image,box,box.left+8,footerY,label,textWidth,bodyHeight,bodyPoints);
            footerY+=bodyHeight;
        }
        if(legendCount&&(!eastOutside||eastColumns)){
            const int defaultColumns=requestedColumns?requestedColumns:(legendCount+styledRows-1)/styledRows;
            const int columns=eastColumns?eastColumns:positioned
                ?std::min(defaultColumns,std::max(1,(area.right-area.left)/42)):defaultColumns;
            const int rowHeight=positioned?std::min(legendHeight,area.bottom-area.top):legendHeight;
            const int rows=(eastColumns||positioned)?std::min((legendCount+columns-1)/columns,
                std::max(1,(area.bottom-area.top)/rowHeight)):styledRows;
            const int availableWidth=legendBelow?tileWidth:area.right-area.left;
            const int preferred=static_cast<int>(std::ceil(legendTextWidth*legendPoints*.72))+28;
            const int width=eastColumns?eastCell:(requestedColumns||positioned)
                ?std::max(1,std::min((availableWidth-12)/columns,std::max(85,preferred)))
                :std::min(std::max(1,(tileWidth-12)/columns),std::max(tileWidth/4,85));
            const bool west=legendLocation=="northwest"||legendLocation=="southwest";
            const bool south=legendLocation=="southwest"||legendLocation=="southeast";
            const int leftEdge=requestedColumns&&!legendBelow?area.left:box.left;
            const int rightEdge=requestedColumns&&!legendBelow?area.right:box.right;
            const int height=rows*rowHeight;
            const int defaultLeft=eastColumns?area.right+eastGap:west?leftEdge+6:rightEdge-columns*width-6;
            const int defaultTop=eastColumns?area.top+(area.bottom-area.top-height)/2
                :legendBelow?footerY-static_cast<int>(captionLines.size()+contextLines.size())*bodyHeight-height-2
                :south?area.bottom-height-5:area.top+5;
            const auto [left,top]=positioned?legendAnchor(columns*width,height):std::pair{defaultLeft,defaultTop};
            const Bounds legendClip=positioned?area:box;
            drawLegendBorder(left,top,columns*width,height,legendClip);
            for(int index=0;index<std::min(legendCount,rows*columns);++index){
                const auto k=static_cast<std::size_t>(index);
                const auto label=legendLabel(k);
                const int column=requestedColumns||eastColumns||positioned?index%columns:index/rows;
                const int row=requestedColumns||eastColumns||positioned?index/columns:index%rows;
                const int x=left+column*width+3,y=top+row*rowHeight;
                const int swatch=std::min(17,width/4);
                drawLegendSample(k,x,x+swatch,y+rowHeight*.5,legendClip);
                const bool latex=label.find_first_of("$\\")!=std::string::npos;
                movieText(image,legendClip,x+swatch+4,y,label,width-swatch-8,rowHeight,legendPoints,latex);
            }
        }
        return;
    }
    const int titleTop=compactTitle?std::max(box.top,area.top-legendBand-titleBand-6):box.top+(compact?0:5);
    for(std::size_t k=0;k<titleLines.size();++k)text(image,eastColumns?area.left:box.left+8,
        titleTop+static_cast<int>(k)*9*titleFont,titleLines[k],titleFont,
        eastColumns?area.right-area.left:textWidth,{.12,.12,.12},p.latex[0]&&image.commands,image.commands!=nullptr);
    if(p.dimensions==2){
        const int xLabelY=area.bottom+(compact?(image.commands?16:10):(image.commands?23:17)*font);
        text(image,image.commands?area.left:area.left+(area.right-area.left)/3,xLabelY,axisLabel(0),font,area.right-area.left,{.12,.12,.12},p.latex[1],image.commands!=nullptr);
        text(image,box.left+4,area.top-(compact?(image.commands?12:8):(image.commands?16:12)*font),axisLabel(1),font,area.right-area.left,{.12,.12,.12},p.latex[2]);
    }
    int footerY=box.bottom-footer+3;for(const auto& line:captionLines){text(image,box.left+8,footerY,line,contextFont,textWidth,{.12,.12,.12},p.latex[4]&&image.commands);footerY+=9*contextFont+(image.commands?8:0);}for(const auto& line:contextLines){text(image,box.left+8,footerY,line,contextFont,textWidth);footerY+=9*contextFont+(image.commands?8:0);}
    if(legendInHeader){
        const int columns=requestedColumns?requestedColumns:legendCount;
        const int cell=requestedColumns?std::min(textWidth/columns,(legendTextWidth*6+23)*legendFont)
            :std::min(textWidth/columns,columns==1?155*legendFont:35*legendFont);
        const int swatch=std::min(13*legendFont,cell/3);
        const int top=box.top+titleBand+(compact?0:6);
        const int rowHeight=9*legendFont+textPadding;
        const int start=box.left+(box.right-box.left-columns*cell)/2;
        if(requestedColumns)drawLegendBorder(start,top,columns*cell,headerRows*rowHeight,box);
        for(int index=0;index<legendCount;++index){
            const auto k=static_cast<std::size_t>(index);
            const auto label=legendLabel(k);
            const int x=start+(index%columns)*cell,y=top+(index/columns)*rowHeight;
            drawLegendSample(k,x,x+swatch,y+rowHeight*.5,box);
            const bool latex=label.find_first_of("$\\")!=std::string::npos;
            text(image,x+swatch+2,y,label,legendFont,cell-swatch-3,{.12,.12,.12},latex);
        }
    } else if(legendCount&&(!eastOutside||eastColumns)){
        const bool west=legendLocation=="northwest"||legendLocation=="southwest";
        const bool south=legendLocation=="southeast"||legendLocation=="southwest"||legendLocation=="outside";
        const int defaultColumns=requestedColumns?requestedColumns:1;
        const int columns=eastColumns?eastColumns:positioned
            ?std::min(defaultColumns,std::max(1,(area.right-area.left)/(32*legendFont))):defaultColumns;
        const int cell=eastColumns?eastCell:(requestedColumns||positioned)?std::max(1,std::min((area.right-area.left-16)/columns,
            (legendTextWidth*6+26)*legendFont)):180*legendFont;
        const bool explicitLayout=requestedColumns||eastColumns||positioned;
        const int preferredRowHeight=10*legendFont+(explicitLayout?textPadding:0);
        const int rowHeight=positioned?std::min(preferredRowHeight,area.bottom-area.top):preferredRowHeight;
        const int desiredRows=(legendCount+columns-1)/columns;
        const int rows=positioned?std::min(desiredRows,(area.bottom-area.top)/rowHeight):desiredRows;
        const int right=area.right-(requestedColumns?8:0);
        const int defaultLeft=eastColumns?area.right+eastGap:west?area.left+8:std::max(area.left+8,right-columns*cell);
        const int defaultTop=eastColumns?area.top+std::max(0,(area.bottom-area.top-rows*rowHeight)/2)
            :south?std::max(area.top+8,area.bottom-rows*rowHeight):area.top+8;
        const auto [left,top]=positioned?legendAnchor(columns*cell,rows*rowHeight):std::pair{defaultLeft,defaultTop};
        const int shown=std::min(legendCount,std::max(0,(area.bottom-top)/rowHeight)*columns);
        const Bounds legendClip=eastColumns?box:area;
        if(explicitLayout&&shown)drawLegendBorder(left,top,columns*cell,((shown+columns-1)/columns)*rowHeight,legendClip);
        for(int index=0;index<shown;++index) {
            const auto k=static_cast<std::size_t>(index);
            const int x=left+(index%columns)*cell+(explicitLayout?3:0),y=top+(index/columns)*rowHeight;
            const auto label=legendLabel(k);
            const double lineY=y+(explicitLayout?rowHeight*.5:3*legendFont);
            const int swatch=explicitLayout?std::max(1,std::min(15*legendFont,cell/3)):15*legendFont;
            drawLegendSample(k,x,x+swatch,lineY,legendClip);
            const int start=x+(explicitLayout?swatch+4:20*legendFont);
            const bool latex=label.find_first_of("$\\")!=std::string::npos;
            const int labelRight=explicitLayout?std::min(legendClip.right,x+cell):area.right;
            text(image,start,y,label,legendFont,std::max(1,labelRight-start),{.12,.12,.12},latex);
        }
    }
}
void bigEndian(std::vector<unsigned char>& out,std::uint32_t value){for(int shift:{24,16,8,0})out.push_back(static_cast<unsigned char>(value>>shift));}
std::uint32_t crc(const unsigned char* data,std::size_t size){std::uint32_t value=0xffffffffu;for(std::size_t i=0;i<size;++i){value^=data[i];for(int bit=0;bit<8;++bit)value=(value>>1)^((value&1)?0xedb88320u:0u);}return value^0xffffffffu;}
void chunk(std::vector<unsigned char>& png,const char* type,const std::vector<unsigned char>& data){bigEndian(png,static_cast<std::uint32_t>(data.size()));const auto offset=png.size();png.insert(png.end(),type,type+4);png.insert(png.end(),data.begin(),data.end());bigEndian(png,crc(png.data()+offset,data.size()+4));}
std::vector<unsigned char> storedDeflate(Image& image,const std::vector<unsigned char>& raw){
    std::vector<unsigned char> deflate{0x78,0x01};deflate.reserve(raw.size()+raw.size()/65535*5+16);std::uint32_t a=1,b=0;
    for(std::size_t offset=0;offset<raw.size();){image.check();const auto count=std::min<std::size_t>(65535,raw.size()-offset);deflate.push_back(offset+count==raw.size()?1:0);const auto n=static_cast<std::uint16_t>(count),inverse=static_cast<std::uint16_t>(~n);deflate.push_back(static_cast<unsigned char>(n));deflate.push_back(static_cast<unsigned char>(n>>8));deflate.push_back(static_cast<unsigned char>(inverse));deflate.push_back(static_cast<unsigned char>(inverse>>8));for(std::size_t k=0;k<count;++k){const auto value=raw[offset+k];deflate.push_back(value);a=(a+value)%65521;b=(b+a)%65521;}offset+=count;}
    bigEndian(deflate,(b<<16)|a);
    return deflate;
}
std::vector<unsigned char> compressedDeflate(Image& image,const std::vector<unsigned char>& raw){
    image.check(0);
    // The bounded raster has at most 64 million RGB pixels, plus filter bytes.
    const auto size=static_cast<uLong>(raw.size());
    uLongf compressedSize=compressBound(size);
    std::vector<unsigned char> deflate(compressedSize);
    if(compress2(deflate.data(),&compressedSize,raw.data(),size,Z_DEFAULT_COMPRESSION)!=Z_OK)
        throw ExportError("Cannot losslessly compress native PNG.");
    image.check(0);
    deflate.resize(compressedSize);
    return deflate;
}
std::vector<unsigned char> encode(Image& image,const std::string& metadata,const CompactSubplotRaster* packed=nullptr){
    const int width=packed?packed->width:image.options.width;
    const int height=packed?packed->height:image.options.height;
    const auto& pixels=packed?packed->pixels:image.rgb;
    std::vector<unsigned char> raw;raw.reserve(pixels.size()+height);for(int y=0;y<height;++y){image.check();raw.push_back(0);const auto first=pixels.begin()+static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y)*width*3);raw.insert(raw.end(),first,first+width*3);}
    const auto deflate=image.options.compress?compressedDeflate(image,raw):storedDeflate(image,raw);
    std::vector<unsigned char> png{137,80,78,71,13,10,26,10},header;bigEndian(header,static_cast<std::uint32_t>(width));bigEndian(header,static_cast<std::uint32_t>(height));header.insert(header.end(),{8,2,0,0,0});chunk(png,"IHDR",header);
    std::vector<unsigned char> physical;const auto ppm=static_cast<std::uint32_t>(std::lround(image.options.dpi/.0254));bigEndian(physical,ppm);bigEndian(physical,ppm);physical.push_back(1);chunk(png,"pHYs",physical);
    std::vector<unsigned char> description{'D','e','s','c','r','i','p','t','i','o','n',0,0,0,0,0};description.reserve(description.size()+metadata.size());for(const char value:metadata)description.push_back(static_cast<unsigned char>(value));chunk(png,"iTXt",description);chunk(png,"IDAT",deflate);chunk(png,"IEND",{});return png;
}
void atomicWrite(const std::filesystem::path& target,const std::vector<unsigned char>& bytes,bool overwrite,
                 const std::shared_ptr<std::atomic_bool>& cancellation={}){
    const auto checkCancelled=[&]{
        if(cancellation&&cancellation->load(std::memory_order_relaxed))throw ExportError("Figure export cancelled.");
    };
    checkCancelled();
    if(!target.is_absolute()||target.filename().empty()||!std::filesystem::is_directory(target.parent_path()))throw ExportError("Figure destination must be an absolute file in an existing directory.");
    if(!overwrite&&std::filesystem::exists(target))throw ExportError("Figure destination already exists; set overwrite=1 explicitly.");
    static std::atomic_uint64_t serial{0};auto temporary=target;temporary+=std::filesystem::path(".penta-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(serial.fetch_add(1))+".tmp");
    try{
#ifdef _WIN32
        const HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(file==INVALID_HANDLE_VALUE)throw ExportError("Cannot create temporary PNG export.");
        bool good=true;for(std::size_t offset=0;offset<bytes.size();){const DWORD count=static_cast<DWORD>(std::min<std::size_t>(1048576,bytes.size()-offset));DWORD written=0;if(!WriteFile(file,bytes.data()+offset,count,&written,nullptr)||written!=count){good=false;break;}offset+=count;}good=FlushFileBuffers(file)&&good;CloseHandle(file);if(!good)throw ExportError("Cannot write complete native PNG.");
        checkCancelled();
        if(!MoveFileExW(temporary.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH|(overwrite?MOVEFILE_REPLACE_EXISTING:0)))throw ExportError("Cannot safely commit PNG destination; an existing file was not changed.");
#else
        const int file=open(temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);if(file<0)throw ExportError("Cannot create temporary PNG export.");bool good=true;for(std::size_t offset=0;offset<bytes.size();){const auto written=write(file,bytes.data()+offset,bytes.size()-offset);if(written<=0){good=false;break;}offset+=static_cast<std::size_t>(written);}if(close(file)!=0)good=false;if(!good)throw ExportError("Cannot write complete native PNG.");
        checkCancelled();
        if(overwrite)std::filesystem::rename(temporary,target);else{std::filesystem::create_hard_link(temporary,target);std::filesystem::remove(temporary);}
#endif
    }catch(...){std::error_code ignored;std::filesystem::remove(temporary,ignored);throw;}
}
}
namespace {
void validateRaster(const std::vector<NativePanel>& panels,const PngOptions& options){
    if(options.width<160||options.height<120||options.width>16000||options.height>16000||options.dpi<36||options.dpi>1200||options.maximumPixels>64000000||static_cast<std::size_t>(options.width)*options.height>options.maximumPixels||panels.empty()||panels.size()>64||options.maximumPoints>2000000)throw ExportError("Native PNG size, DPI, panel count or memory budget is invalid.");

}
std::string rasterPanels(Image& image,const std::vector<NativePanel>& panels,const PngOptions& options,
                         std::vector<SubplotPixelRect>* tiles=nullptr){
    int rows=options.rows,columns=options.columns;if(rows==0&&columns==0){columns=static_cast<int>(std::ceil(std::sqrt(panels.size())));rows=(static_cast<int>(panels.size())+columns-1)/columns;}if(rows<1||columns<1||rows>64||columns>64||rows*columns>64)throw ExportError("Native PNG panel grid is invalid.");
    const auto edges=[](int extent,int count,const std::vector<int>& weights) {
        std::vector<int> span(static_cast<std::size_t>(count)+1);
        if(weights.empty()){for(int k=0;k<=count;++k)span[k]=k*extent/count;return span;}
        if(weights.size()!=static_cast<std::size_t>(count))throw ExportError("The figure grid weights have an invalid shape.");
        std::int64_t total=0;
        for(const auto weight:weights){if(weight<=0)throw ExportError("Figure grid weights must be positive.");total+=weight;}
        std::int64_t offset=0;
        for(int k=0;k<count;++k){offset+=weights[k];span[k+1]=static_cast<int>(extent*offset/total);}
        return span;
    };
    const auto x=edges(options.width,columns,options.columnWeights);
    const auto y=edges(options.height,rows,options.rowWeights);
    std::string metadata=image.commands?"Pentarnion Studio native CPU projection, vector paths and native mathematical typography.\n":"Pentarnion Studio native CPU projection. Bitmap annotations; UTF-8 source labels retained below.\n";std::size_t aggregate=0;
    for(std::size_t index=0;index<panels.size();++index){image.check();const auto& p=panels[index];aggregate+=p.vectors.size()+p.particleMarkers.size();for(const auto& c:p.curves)aggregate+=c.points.size();if(p.mesh)aggregate+=p.mesh->points.size();if(p.graph)aggregate+=p.graph->positions.size()+p.graph->edges.size();if(aggregate>options.maximumPoints)throw ExportError("Native PNG aggregate plot-point budget exceeded.");
        const bool explicitPlacement=options.rows!=0||options.columns!=0;const int row=explicitPlacement?p.row:static_cast<int>(index)/columns,column=explicitPlacement?p.column:static_cast<int>(index)%columns;
        if(row<0||column<0||p.rowSpan<1||p.columnSpan<1||row+p.rowSpan>rows||column+p.columnSpan>columns)throw ExportError("Native PNG panel placement is outside its grid.");
        const int left=x[column],top=y[row],right=x[column+p.columnSpan],bottom=y[row+p.rowSpan];
        if(tiles)tiles->push_back({left,top,right-left,bottom-top});
        panel(image,p,{left,top,right-1,bottom-1});
        for(const auto& value:{p.title,p.xLabel,p.yLabel,p.zLabel,p.caption,p.context}){if(value.size()>65536||metadata.size()>1048576-value.size())throw ExportError("Native PNG annotation metadata exceeds 1 MiB.");metadata+=value;metadata+='\n';}
        if(!p.vectors.empty()||!p.basisLabels.empty()){
            std::size_t estimate=256+p.algebraId.size();for(const auto& label:p.basisLabels)estimate+=label.size()*6+8;
            if(p.algebraId.size()>65536||!std::isfinite(p.gamma))throw ExportError("Invalid native algebra projection identity/context.");
            for(const auto& vector:p.vectors){const auto count=vector.allCoefficients().size();if(vector.label.size()>65536||count>64)throw ExportError("Original algebra vector metadata exceeds its bounded shape.");const auto bytes=128+vector.label.size()*6+count*32;if(bytes>1048576-estimate)throw ExportError("Original algebra vector metadata exceeds the PNG1 MiB budget.");estimate+=bytes;}
            if(estimate>1048576-metadata.size())throw ExportError("Original algebra vector metadata exceeds the PNG1 MiB budget.");
            using Json=nlohmann::json;Json original={{"kind","algebra_projection"},{"algebra_id",p.algebraId},{"gamma",p.gamma},{"basis_labels",p.basisLabels},{"axes",p.axes},{"dimensions",p.dimensions},{"vectors",Json::array()}};
            for(const auto& vector:p.vectors){const auto coefficients=vector.allCoefficients();original["vectors"].push_back({{"label",vector.label},{"coefficients",std::vector<double>(coefficients.begin(),coefficients.end())}});}
            const auto bytes=original.dump();if(bytes.size()>=1048576||metadata.size()>=1048576-bytes.size())throw ExportError("Original algebra vector metadata exceeds the PNG1 MiB budget.");metadata+=bytes;metadata+='\n';
        }
        if(p.graph)for(const auto& label:p.graph->labels){if(metadata.size()+label.size()+1>1048576)throw ExportError("Graph label metadata exceeds the PNG budget.");metadata+=label;metadata+='\n';}
    }
    return metadata;

}
}
namespace {
struct RenderedFrame {
    std::vector<unsigned char> pixels;
    std::string metadata;
};
RenderedFrame paintRgbFrame(const std::vector<NativePanel>& panels,const PngOptions& options,
                            const std::filesystem::path& directory,std::vector<SubplotPixelRect>* tiles=nullptr){
    validateRaster(panels,options);
    const bool styled=options.movieFigureStyle&&vectorPlotSupportsRgb24(directory);
    std::vector<VectorCommand> commands;
    std::size_t segments=0;
    bool nativeGeometry=false;
    if(styled){
        for(const auto& panel:panels){
            nativeGeometry|=panel.dimensions==3||panel.mesh.has_value()||panel.graph.has_value();
            for(const auto& curve:panel.curves)segments+=curve.points.size();
        }
        // Keep the native z-buffer for spatial meshes and avoid producing an
        // unbounded command stream for long, densely sampled traces.
        nativeGeometry|=segments>500000;
    }
    Image image(options,styled?&commands:nullptr,nativeGeometry);
    auto metadata=rasterPanels(image,panels,options,tiles);
    if(!styled)return {std::move(image.rgb),std::move(metadata)};
    auto pixels=renderVector(commands,options.width,options.height,options.dpi,PENTA_VECTOR_FORMAT_RGB24,
        metadata,directory,options.cancellation,image.rgb);
    if(pixels.size()!=static_cast<std::size_t>(options.width)*options.height*3)
        throw ExportError("The movie renderer returned an incomplete RGB frame.");
    return {std::move(pixels),std::move(metadata)};
}

void writeRasterPng(Image& image,const std::string& metadata,const std::filesystem::path& path,
                    std::span<const SubplotPixelRect> tiles){
    const auto& options=image.options;
    std::optional<CompactSubplotRaster> packed;
    if(!tiles.empty()){
        const auto stride=static_cast<std::size_t>(options.width)*3;
        packed=compactSubplotRaster(image.rgb.data(),stride,options.width,options.height,
                                    options.dpi,tiles,options.cancellation.get());
    }
    image.check(0);
    atomicWrite(path,encode(image,metadata,packed?&*packed:nullptr),options.overwrite,options.cancellation);
}
}
std::vector<unsigned char> rasterRgb(const std::vector<NativePanel>& panels,const PngOptions& options,
                                     const std::filesystem::path& directory){
    return paintRgbFrame(panels,options,directory).pixels;
}
void writePng(const std::vector<NativePanel>& panels,const std::filesystem::path& path,const PngOptions& options,const std::filesystem::path& directory){
    std::vector<SubplotPixelRect> tiles;
    const bool single2d=panels.size()==1&&panels.front().dimensions==2
        &&((options.rows==0&&options.columns==0)||(options.rows==1&&options.columns==1));
    const auto captureTiles=options.compactLayout&&(panels.size()>1||single2d)?&tiles:nullptr;
    if(options.movieFigureStyle){
        auto rendered=paintRgbFrame(panels,options,directory,captureTiles);
        std::vector<VectorCommand> unused;
        Image encoded(options,&unused);
        encoded.rgb=std::move(rendered.pixels);
        writeRasterPng(encoded,rendered.metadata,path,tiles);
        return;
    }
    validateRaster(panels,options);
    if(options.mathTypography&&vectorPlotAvailable(directory)){
        std::vector<VectorCommand> commands;
        Image image(options,&commands);
        const auto metadata=rasterPanels(image,panels,options,captureTiles);
        if(captureTiles){
            if(!vectorPlotSupportsRgb24(directory))throw ExportError("Compact PNG layout with mathematical typography requires RGB raster output from the native plot module.");
            image.rgb=renderVector(commands,options.width,options.height,options.dpi,PENTA_VECTOR_FORMAT_RGB24,metadata,directory,options.cancellation);
            if(image.rgb.size()!=static_cast<std::size_t>(options.width)*options.height*3)
                throw ExportError("The native plot renderer returned an incomplete RGB image.");
            writeRasterPng(image,metadata,path,tiles);
        }else{
            const auto bytes=renderVector(commands,options.width,options.height,options.dpi,PENTA_VECTOR_FORMAT_PNG,metadata,directory,options.cancellation);
            atomicWrite(path,bytes,options.overwrite,options.cancellation);
        }
        return;
    }
    Image image(options);
    const auto metadata=rasterPanels(image,panels,options,captureTiles);
    writeRasterPng(image,metadata,path,tiles);
}
void writeVector(const std::vector<NativePanel>& panels,const std::filesystem::path& path,const PngOptions& options,const std::filesystem::path& directory){
    if(options.compactLayout)throw ExportError("Compact subplot layout requires PNG export.");
    validateRaster(panels,options);std::vector<VectorCommand> commands;Image image(options,&commands);const auto metadata=rasterPanels(image,panels,options);auto extension=path.extension().string();std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});if(extension!=".svg"&&extension!=".pdf")throw ExportError("Native vector exports require SVG or PDF.");atomicWrite(path,renderVector(commands,options.width,options.height,options.dpi,extension==".pdf"?PENTA_VECTOR_FORMAT_PDF:PENTA_VECTOR_FORMAT_SVG,metadata,directory,options.cancellation),options.overwrite,options.cancellation);
}
void NativeFigureScene::ingest(const runtime::FigureAction& action){
    using runtime::FigureActionKind;const auto kind=action.kind;
    if(kind==FigureActionKind::SavePlotTemplate||kind==FigureActionKind::ShowMovie||kind==FigureActionKind::HideMovie||kind==FigureActionKind::ExportPlot||kind==FigureActionKind::SetAnimationPlaying||kind==FigureActionKind::LinkAxes||kind==FigureActionKind::Dock||kind==FigureActionKind::Undock||kind==FigureActionKind::TileStudio||kind==FigureActionKind::TileDesktop)return;
    if(kind==FigureActionKind::CloseAll){figures_.clear();selected_=0;return;}
    if(kind==FigureActionKind::SelectNew){int number=1;while(figures_.contains(number))++number;if(number>64)throw ExportError("At most 64 headless figures may be open.");selected_=number;figures_[number].generation=++generation_;return;}
    int number=action.figure? action.figure:selected_?selected_:1;if(number<1||number>64)throw ExportError("Headless figure number must be 1..64.");
    if(kind==FigureActionKind::Close){figures_.erase(number);if(selected_==number)selected_=figures_.empty()?0:figures_.begin()->first;return;}
    if(kind==FigureActionKind::Clear){
        if(auto found=figures_.find(number);found!=figures_.end()){
            const auto generation=found->second.generation;
            found->second=Figure{};
            found->second.generation=generation;
        }
        return;
    }
    if(kind==FigureActionKind::SetCamera||kind==FigureActionKind::LinkCameras){
        const auto found=figures_.find(number);
        if(found==figures_.end())throw ExportError("Select an open figure for camera changes.");
        auto& figure=found->second;
        if(kind==FigureActionKind::LinkCameras){
            auto links=action.linkedPanels;
            if(!links.empty()){
                const auto first=figure.panels.find(links.front());
                if(first==figure.panels.end())throw ExportError("Linked camera requires an existing 3D subplot.");
                for(const auto index:links)
                    if(!figure.panels.contains(index)||figure.panels.at(index).dimensions!=3)
                        throw ExportError("Linked cameras require existing 3D subplots.");
                for(const auto index:links){
                    auto& panel=figure.panels.at(index);
                    panel.cameraAzimuth=first->second.cameraAzimuth;
                    panel.cameraElevation=first->second.cameraElevation;
                    panel.cameraRoll=first->second.cameraRoll;
                    panel.cameraZoom=first->second.cameraZoom;
                    panel.cameraFocus=first->second.cameraFocus;
                }
            }
            figure.linkedCameras=std::move(links);
        } else {
            const auto index=action.subplotIndex;
            const auto panel=figure.panels.find(index);
            if(panel==figure.panels.end()||panel->second.dimensions!=3)
                throw ExportError("figcamera requires an existing three-dimensional subplot.");
            panel->second.cameraAzimuth=action.cameraAzimuth;
            panel->second.cameraElevation=action.cameraElevation;
            panel->second.cameraRoll=0;
            if(std::ranges::find(figure.linkedCameras,index)!=figure.linkedCameras.end()){
                for(const auto linked:figure.linkedCameras){
                    auto& item=figure.panels.at(linked);
                    item.cameraAzimuth=action.cameraAzimuth;
                    item.cameraElevation=action.cameraElevation;
                    item.cameraRoll=0;
                }
            }
        }
        return;
    }
    selected_=number;auto& figure=figures_[number];if(!figure.generation)figure.generation=++generation_;
    if(kind==FigureActionKind::Select)return;
    if(kind==FigureActionKind::Subplot){if(action.rows<1||action.columns<1||action.rows*action.columns>64||action.subplotIndex<1||action.subplotIndex>action.rows*action.columns)throw ExportError("Invalid native subplot grid.");figure.rows=action.rows;figure.columns=action.columns;figure.active=action.subplotIndex;figure.placements.clear();figure.rowWeights.clear();figure.columnWeights.clear();return;}
    auto& p=figure.panels[figure.active];p.row=(figure.active-1)/figure.columns;p.column=(figure.active-1)%figure.columns;
    if(kind==FigureActionKind::SetAnimation||kind==FigureActionKind::SelectAnimationFrame){
        const auto data=kind==FigureActionKind::SetAnimation?action.animation:figure.animations[figure.active];if(!data)throw ExportError("The selected native subplot has no field animation.");const auto index=kind==FigureActionKind::SetAnimation?0:action.animationFrame;
        auto next=fieldAnimationFrame(*data,index);auto style=p.style;if(kind==FigureActionKind::SetAnimation)style.limits=next.style.limits;style.colorLimits=next.style.colorLimits;style.hold=false;style.legendVisible=data->dimension==1;
        if(kind==FigureActionKind::SelectAnimationFrame){const auto previous=fieldAnimationFrame(*data,figure.animationFrames[figure.active]);if(p.title!=previous.title)next.title=p.title;if(!p.xLabel.empty())next.xLabel=p.xLabel;if(!p.yLabel.empty())next.yLabel=p.yLabel;if(!p.zLabel.empty())next.zLabel=p.zLabel;}
                if(kind==FigureActionKind::SelectAnimationFrame){
            next.cameraAzimuth=p.cameraAzimuth;next.cameraElevation=p.cameraElevation;
            next.cameraRoll=p.cameraRoll;next.cameraZoom=p.cameraZoom;next.cameraFocus=p.cameraFocus;
        }
        p=std::move(next);p.style=std::move(style);p.row=(figure.active-1)/figure.columns;p.column=(figure.active-1)%figure.columns;figure.animations[figure.active]=data;figure.animationFrames[figure.active]=index;return;
    }
    if(kind==FigureActionKind::ApplyPlotTemplate){if(!action.plotTemplate)throw ExportError("Missing plot template.");validatePlotTemplate(*action.plotTemplate);p.style=action.plotTemplate->style;p.title=action.plotTemplate->labels[0];p.xLabel=action.plotTemplate->labels[1];p.yLabel=action.plotTemplate->labels[2];p.zLabel=action.plotTemplate->labels[3];p.caption=action.plotTemplate->labels[4];p.latex=action.plotTemplate->latex;return;}
    if(kind==FigureActionKind::ConfigurePlot){if(!action.plotStyle)throw ExportError("Missing plot style patch.");p.style=runtime::patchedPlotStyle(p.style,*action.plotStyle);return;}
    if(kind==FigureActionKind::SetTitle){p.title=action.text;p.latex[0]=action.latex;return;}if(kind==FigureActionKind::SetXLabel){p.xLabel=action.text;p.latex[1]=action.latex;return;}if(kind==FigureActionKind::SetYLabel){p.yLabel=action.text;p.latex[2]=action.latex;return;}if(kind==FigureActionKind::SetZLabel){p.zLabel=action.text;p.latex[3]=action.latex;return;}if(kind==FigureActionKind::SetCaption){p.caption=action.text;p.latex[4]=action.latex;return;}
    if(kind!=FigureActionKind::Plot)throw ExportError("Unknown native plot action.");
    if(action.graph){if(p.style.hold&&(!p.curves.empty()||!p.vectors.empty()||p.mesh||p.graph))throw ExportError("Use a separate subplot for a graph view; held graph overlays are unsupported.");validateGraphView(*action.graph);if(figure.animations.erase(figure.active)){p.style.limits={};p.style.colorLimits.reset();}p.dimensions=action.dimensions;p.axes=action.axes;p.basisLabels.clear();p.algebraId.clear();p.curves.clear();p.vectors.clear();p.mesh.reset();p.graph=action.graph;p.style.equalUnits=true;p.context="Graph: "+std::to_string(p.graph->positions.size())+" nodes, "+std::to_string(p.graph->edges.size())+" stable edge IDs";return;}
    if(p.graph&&p.style.hold)throw ExportError("Use separate subplots for graph and numeric plot overlays.");
    p.graph.reset();
    if(p.style.hold&&(!p.curves.empty()||!p.vectors.empty()||p.mesh)&&p.dimensions!=action.dimensions)throw ExportError("Held plots must use the same dimensions.");
    if(p.style.hold&&(!p.curves.empty()||!p.vectors.empty()||p.mesh)&&p.axes!=action.axes)throw ExportError("Held plots must use the same coordinate axes.");
    if(p.style.hold&&(!p.curves.empty()||!p.vectors.empty()||p.mesh)&&(p.basisLabels!=action.basisLabels||(!p.basisLabels.empty()&&p.algebraId!=action.algebraId)))throw ExportError("Held algebra projections must use the same immutable definition and basis.");
    if(p.style.hold&&p.mesh&&action.mesh)throw ExportError("Holding two field meshes in one plot is currently unsupported; use separate subplots.");
    if (figure.animations.erase(figure.active)) {
        p.style.limits = {};
        p.style.colorLimits.reset();
        p.algebraId.clear();
    }
    figure.animationFrames.erase(figure.active);
    if(!p.style.hold){p.curves.clear();p.vectors.clear();p.mesh.reset();}
    if (!p.style.hold || !action.algebraId.empty()) {
        p.algebraId = action.algebraId;
        p.gamma = action.gamma;
    }
    p.dimensions=action.dimensions;p.axes=action.axes;p.basisLabels=action.basisLabels;p.curves.insert(p.curves.end(),action.curves.begin(),action.curves.end());p.vectors.insert(p.vectors.end(),action.vectors.begin(),action.vectors.end());if(action.mesh){p.mesh=action.mesh;if(action.mesh->elementEdges)p.style.equalUnits=true;}
    if(p.curves.size()+p.vectors.size()>256)throw ExportError("Held plots exceed 256 series.");
    if (p.algebraId.empty())
        p.context = p.dimensions == 2 ? "Coordinates (x, y)" : "Coordinates (x, y, z)";
    else if (p.algebraId == "A_gamma_v1")
        p.context = runtime::plotDisplayAlgebraId(p.algebraId) + " | \xCE\xB3=" + plotting::number(p.gamma);
    else
        p.context = runtime::plotDisplayAlgebraId(p.algebraId) + " | " +
            std::to_string(p.basisLabels.size()) + " real coefficients retained";
}
std::uint64_t NativeFigureScene::generation(int figure)const{
    const auto found=figures_.find(figure);
    if(found==figures_.end())throw ExportError("The requested figure is closed or has not been created.");
    return found->second.generation;
}
std::pair<int,int> NativeFigureScene::layout(int figure)const{
    const auto found=figures_.find(figure);
    if(found==figures_.end())throw ExportError("The requested figure is closed or has not been created.");
    return {found->second.rows,found->second.columns};
}
void NativeFigureScene::projectLayout(int figure,PngOptions& options)const{
    const auto& state=figures_.at(figure?figure:selected_);
    options.rows=state.rows;options.columns=state.columns;
    options.rowWeights=state.rowWeights;options.columnWeights=state.columnWeights;
}
void NativeFigureScene::applyMovieView(const MovieView& view) {
    if(view.authoritative)std::erase_if(figures_,[&](const auto& entry){return !view.figures.contains(entry.first);});
    if(view.selected&&figures_.contains(view.selected))selected_=view.selected;
    for(const auto& [id,patch]:view.figures){
        const auto item=figures_.find(id);
        if(item==figures_.end())continue;
        auto& figure=item->second;
        figure.rows=patch.rows;figure.columns=patch.columns;
        figure.rowWeights=patch.rowWeights;figure.columnWeights=patch.columnWeights;
        figure.linkedCameras=patch.linkedCameras;
        for(const auto& [index,prior]:patch.panels){
            const auto it=figure.panels.find(index);
            if(it==figure.panels.end())continue;
            auto& panel=it->second;
            if(prior.placement)figure.placements[index]=*prior.placement;
            else figure.placements.erase(index);
            if(prior.fieldFrameAndCoefficient) {
                const auto field=figure.animations.find(index);
                const auto [frame,coefficient]=*prior.fieldFrameAndCoefficient;
                if(field!=figure.animations.end()&&frame<field->second->selectedFrames.size()&&coefficient<field->second->components){
                    auto drawn=fieldAnimationFrame(*field->second,frame,coefficient);
                    panel.curves=std::move(drawn.curves);panel.mesh=std::move(drawn.mesh);panel.context=std::move(drawn.context);
                    const auto range=field->second->coefficientRanges[coefficient];
                    panel.style.colorLimits=range;
                    panel.style.limits[field->second->dimension==1?1:2]=range;
                    figure.animationFrames[index]=frame;
                }
            }
            if(panel.dimensions==3&&prior.angleAndZoom){
                const auto values=*prior.angleAndZoom;
                panel.cameraAzimuth=values[0];panel.cameraElevation=values[1];
                panel.cameraRoll=values[2];panel.cameraZoom=values[3];panel.cameraFocus=prior.cameraFocus;
            }
            if(panel.dimensions==2)
                for(std::size_t axis=0;axis<2;++axis)
                    if(prior.axisLimits[axis])panel.style.limits[axis]=prior.axisLimits[axis];
        }
    }
}
std::vector<NativePanel> NativeFigureScene::panels(int figure,int subplot)const{
    const auto found=figures_.find(figure?figure:selected_);if(found==figures_.end())throw ExportError("Requested headless figure is not open.");std::vector<NativePanel> result;
    for(const auto& [index,p]:found->second.panels)if((subplot==0||subplot==index)&&(!p.curves.empty()||!p.vectors.empty()||p.mesh||p.graph)){auto copy=p;copy.row=(index-1)/found->second.columns;copy.column=(index-1)%found->second.columns;
        if(const auto place=found->second.placements.find(index);place!=found->second.placements.end()){
            copy.row=place->second.row;copy.column=place->second.column;
            copy.rowSpan=place->second.rowSpan;copy.columnSpan=place->second.columnSpan;
        }
        result.push_back(std::move(copy));}
    if(result.empty())throw ExportError("Requested headless figure/subplot has no plot data.");
    return result;
}
PlotTemplate NativeFigureScene::currentTemplate(int figure,int subplot)const{const auto item=figures_.find(figure?figure:selected_);if(item==figures_.end())throw ExportError("Select a headless figure before saving its template.");const auto panel=item->second.panels.find(subplot?subplot:item->second.active);if(panel==item->second.panels.end())throw ExportError("Selected headless subplot has no style or labels.");const auto& p=panel->second;return {p.style,{p.title,p.xLabel,p.yLabel,p.zLabel,p.caption},p.latex};}
void NativeFigureScene::exportCurrentPng(const std::filesystem::path& path,PngOptions options,int figure,int subplot)const{
    const auto found=figures_.find(figure?figure:selected_);
    if(found==figures_.end())throw ExportError("Requested headless figure is not open.");
    auto items=panels(figure,subplot);
    if(subplot){
        items.front().row=items.front().column=0;
        options.rows=options.columns=1;
        options.compactLayout=false;
    }else{
        options.rows=found->second.rows;
        options.columns=found->second.columns;
    }
    writePng(items,path,options);
}
void NativeFigureScene::exportCurrentVector(const std::filesystem::path& path,PngOptions options,int figure,int subplot,const std::filesystem::path& directory)const{
    const auto found=figures_.find(figure?figure:selected_);if(found==figures_.end())throw ExportError("Requested headless figure is not open.");auto items=panels(figure,subplot);if(subplot){items.front().row=items.front().column=0;options.rows=options.columns=1;}else{options.rows=found->second.rows;options.columns=found->second.columns;}writeVector(items,path,options,directory);
}

void NativeFigureScene::exportCurrentJpeg(const std::filesystem::path& path,PngOptions options,int figure,int subplot,
    const std::function<std::vector<unsigned char>(int,int,int,const std::vector<unsigned char>&)>& encode) const {
    if(options.compactLayout)throw ExportError("Compact subplot layout requires PNG export.");
    if(!encode)throw ExportError("JPEG compression is unavailable in this execution profile.");
    const auto found=figures_.find(figure?figure:selected_);
    if(found==figures_.end())throw ExportError("Requested figure is not open.");
    auto items=panels(figure,subplot);
    if(subplot){items.front().row=items.front().column=0;options.rows=options.columns=1;}
    else{options.rows=found->second.rows;options.columns=found->second.columns;}
    auto rgb=rasterRgb(items,options);
    const auto bytes=encode(options.width,options.height,options.dpi,rgb);
    if(bytes.empty())throw ExportError("JPEG compression returned no image bytes.");
    atomicWrite(path,bytes,options.overwrite,options.cancellation);
}

std::vector<unsigned char> NativeFigureScene::worksheetPlotPreview(std::shared_ptr<std::atomic_bool> cancellation,
    const std::function<std::vector<unsigned char>(int,int,int,const std::vector<unsigned char>&)>& compress,
    const std::filesystem::path& moduleDirectory) const {
    const auto figure=figures_.find(selected_);
    if(figure==figures_.end())return {};
    const bool hasData=std::any_of(figure->second.panels.begin(),figure->second.panels.end(),[](const auto& item){
        const auto& panel=item.second;
        return !panel.curves.empty()||!panel.vectors.empty()||panel.mesh||panel.graph;
    });
    if(!hasData)return {};
    PngOptions options;
    options.width=480;
    options.height=320;
    options.dpi=96;
    projectLayout(selected_,options);
    options.maximumPixels=480*320;
    options.maximumPoints=200000;
    options.maximumRasterOperations=10000000;
    options.cancellation=std::move(cancellation);
    const auto items=panels();
    constexpr std::size_t imageAllowance=64*1024;
    const auto render=[&] {
        const auto rgb=rasterRgb(items,options,moduleDirectory);
        return compress(options.width,options.height,options.dpi,rgb);
    };
    if(vectorPlotSupportsRgb24(moduleDirectory)) {
        options.movieFigureStyle=true;
        try {
            auto styled=render();
            if(!styled.empty()&&styled.size()<=imageAllowance)return styled;
        } catch(const ExportError&) {
            if(options.cancellation&&options.cancellation->load(std::memory_order_relaxed))throw;
        }
        // An unsupported presentation or a larger PNG can still have a bounded
        // reference preview using the native raster path.
        options.movieFigureStyle=false;
    }
    auto png=render();
    if(png.empty())throw ExportError("The worksheet plot preview encoder returned no image.");
    if(png.size()>imageAllowance)throw ExportError("The worksheet plot preview exceeds its image allowance.");
    return png;
}

bool worksheetExportAction(const runtime::FigureAction& action) noexcept {
    return action.kind==runtime::FigureActionKind::ExportPlot || action.kind==runtime::FigureActionKind::SavePlotTemplate;
}

std::size_t worksheetFigurePayload(const runtime::FigureAction& action) noexcept {
    std::size_t points=0;
    for(const auto& curve:action.curves)points+=curve.points.size();
    for(const auto& vector:action.vectors)points+=vector.allCoefficients().size();
    if(action.mesh)points+=action.mesh->points.size()+action.mesh->triangles.size()+action.mesh->segments.size();
    if(action.graph)points+=action.graph->positions.size()+action.graph->edges.size();
    if(action.animation)points+=action.animation->values.size();
    return points;
}

void applyWorksheetFigureAction(NativeFigureScene& scene,const runtime::FigureAction& action,
                                const runtime::ExecutionOptions& options) {
    using runtime::FigureActionKind;
    if(options.cancellation&&options.cancellation->load(std::memory_order_relaxed))
        throw ExportError("Worksheet figure action cancelled.");
    if(!worksheetExportAction(action)){
        scene.ingest(action);
        return;
    }
    const auto filename=std::filesystem::path(std::u8string(action.text.begin(),action.text.end()));
    const auto settings=action.exportOptions.value_or(runtime::FigureExportOptions{});
    if(action.kind==FigureActionKind::SavePlotTemplate){
        writePlotTemplate(scene.currentTemplate(action.figure),filename,settings.overwrite);
        return;
    }
    auto extension=filename.extension().string();
    std::transform(extension.begin(),extension.end(),extension.begin(),
                   [](unsigned char c){return static_cast<char>(std::tolower(c));});
    PngOptions output;
    output.dpi=settings.dpi;
    output.overwrite=settings.overwrite;
    output.cancellation=options.cancellation;
    output.compactLayout=settings.compactLayout;
    if(settings.widthCm>0){
        const double width=settings.widthCm*settings.dpi/2.54,height=settings.heightCm*settings.dpi/2.54;
        if(width>16000||height>16000)throw ExportError("Requested export dimensions exceed 16000 pixels per side.");
        output.width=static_cast<int>(std::lround(width));
        output.height=static_cast<int>(std::lround(height));
    }
    if(extension==".png")scene.exportCurrentPng(filename,output,action.figure,settings.subplot);
    else if(extension==".svg"||extension==".pdf")
        scene.exportCurrentVector(filename,output,action.figure,settings.subplot,options.numericModuleDirectory);
    else if(extension==".jpg"||extension==".jpeg")
        scene.exportCurrentJpeg(filename,output,action.figure,settings.subplot,options.encodeWorksheetJpeg);
    else throw ExportError("Worksheet figure export supports PNG, JPEG, SVG and PDF.");
}
}
