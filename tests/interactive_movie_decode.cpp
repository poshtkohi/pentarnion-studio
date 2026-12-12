#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using Bytes=std::vector<unsigned char>;
using Size=std::size_t;
Bytes read(const std::filesystem::path& file){
    std::ifstream stream(file,std::ios::binary);
    if(!stream)throw std::runtime_error("Cannot read fixture");
    return {std::istreambuf_iterator<char>(stream),{}};
}
void require(bool good,const char* message){
    if(!good)throw std::runtime_error(message);
}
unsigned le(const Bytes& file,Size i){
    return unsigned(file.at(i))|(unsigned(file.at(i+1))<<8)|(unsigned(file.at(i+2))<<16)|(unsigned(file.at(i+3))<<24);
}
unsigned be(const Bytes& file,Size i){
    return (unsigned(file.at(i))<<24)|(unsigned(file.at(i+1))<<16)|(unsigned(file.at(i+2))<<8)|unsigned(file.at(i+3));
}
bool tag(const Bytes& file,Size index,std::string_view name){
    return index+name.size()<=file.size()&&std::equal(name.begin(),name.end(),file.begin()+index);
}
Size readPng(const std::filesystem::path& path,unsigned width,unsigned height,Bytes& pixels){
    const auto file=read(path);
    require(tag(file,1,"PNG")&&tag(file,12,"IHDR")&&be(file,16)==width&&be(file,20)==height&&file.at(24)==8&&file.at(25)==2,
        "PNG signature or IHDR mismatch");
    Bytes zlib;
    for(Size offset=8;offset+12<=file.size();){
        const auto size=be(file,offset);
        require(size<=file.size()-offset-12,"PNG chunk exceeds file");
        if(tag(file,offset+4,"IDAT"))
            zlib.insert(zlib.end(),file.begin()+offset+8,file.begin()+offset+8+size);
        offset+=12+size;
    }
    require(zlib.size()>6&&zlib[0]==0x78,"Unexpected PNG zlib wrapper");
    for(Size offset=2;;){
        const auto end=zlib.at(offset++);
        require(end==0||end==1,"Expected a stored DEFLATE block");
        const auto size=unsigned(zlib.at(offset))|(unsigned(zlib.at(offset+1))<<8);
        const auto inverse=unsigned(zlib.at(offset+2))|(unsigned(zlib.at(offset+3))<<8);
        offset+=4;
        require((size^inverse)==0xffff&&offset+size<=zlib.size()-4,"Stored DEFLATE block length");
        pixels.insert(pixels.end(),zlib.begin()+offset,zlib.begin()+offset+size);
        offset+=size;
        if(end==1){require(offset+4==zlib.size(),"Unexpected PNG compressed data tail");break;}
    }
    const Size rowSize=1+width*3;
    require(pixels.size()==rowSize*height,"Unexpected PNG pixels length");
    for(Size y=0;y<height;++y)
        require(pixels[y*rowSize]==0,"Unexpected PNG scanline filter");
    return rowSize;
}
}

int main(int argc,char** argv){
    try{
        require(argc==2,"Expected scratch movie directory");
        const auto directory=std::filesystem::path(argv[1]);
        const auto avi=read(directory/"capture.avi");
        require(tag(avi,0,"RIFF")&&le(avi,4)==avi.size()-8&&tag(avi,8,"AVI "),"Invalid RIFF container");
        require(tag(avi,24,"avih")&&le(avi,28)==56,"Missing AVI main header");
        const auto width=le(avi,64),height=le(avi,68),frames=le(avi,48);
        require(width>=160&&width<=16000&&height>=120&&height<=16000&&width%4!=0&&frames==24,
            "Expected 24 odd-stride frames within the renderer dimensions");
        const auto stride=(width*3+3)&~3u;
        Size movi=0,index=0;
        for(Size cursor=12;cursor+8<=avi.size();){
            const auto length=le(avi,cursor+4);
            require(length<=avi.size()-cursor-8,"RIFF chunk exceeds file");
            if(tag(avi,cursor,"LIST")&&tag(avi,cursor+8,"movi"))movi=cursor+8;
            if(tag(avi,cursor,"idx1"))index=cursor+8;
            cursor+=8+length+(length&1u);
        }
        require(movi&&index&&le(avi,index-4)==frames*16,"Invalid movie data or RIFF frame index");
        for(const auto number:{1u,13u,24u}){
            const auto entry=index+(number-1)*16;
            const auto frame=movi+le(avi,entry+8);
            require(tag(avi,entry,"00db")&&tag(avi,frame,"00db")&&le(avi,entry+12)==stride*height&&le(avi,frame+4)==stride*height,
                "Frame index or padded frame size mismatch");
            std::string name=number<10?"frame-000":"frame-00";
            name+=std::to_string(number)+".png";
            Bytes png;
            const auto pngStride=readPng(directory/"matching-frames"/name,width,height,png);
            for(unsigned y=0;y<height;++y){
                const auto aviOffset=frame+8+(height-1-y)*stride;
                const auto pngOffset=y*pngStride+1;
                for(unsigned x=0;x<width;++x){
                    for(unsigned color=0;color<3;++color)
                        require(avi.at(aviOffset+x*3+color)==png.at(pngOffset+x*3+2-color),
                            "AVI/PNG mismatch in frame order, vertical orientation or channel order");
                }
                for(unsigned pad=width*3;pad<stride;++pad)
                    require(avi.at(aviOffset+pad)==0,"AVI row padding must be zeroes");
            }
        }
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
    return 0;
}
