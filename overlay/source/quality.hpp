#pragma once
#include <string>
#include <cstdio>
#include <cerrno>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
namespace quality {
// Only adjust paired handheld scale limits. Never edit shared docked/portable
// dynamic resolution, framebuffer dimensions, or game-specific binary data.
inline bool boost(std::string& text){
    size_t pos[2]{},len[2]{};
    unsigned value[2]{};
    for(unsigned char c:text)if(c<32&&c!='\t'&&c!='\r'&&c!='\n')return false;
    for(size_t i=0;i<text.size();){
        size_t end=text.find('\n',i);
        auto line=text.substr(i,end-i);
        i=end==std::string::npos?text.size():end+1;
        auto start=line.find_first_not_of(" \t");
        if(start==std::string::npos||line.compare(start,9,"red_hdscl"))continue;
        auto axis=line.substr(start+9,1);
        if(axis!="X"&&axis!="Y")return false;
        int k=axis=="Y";
        auto eq=line.find_first_not_of(" \t",start+10);
        if(len[k]||eq==std::string::npos||line[eq]!='=')return false;
        auto p=line.find_first_not_of(" \t",eq+1);
        if(p==std::string::npos||line.compare(p,2,"0."))return false;
        auto q=p+2;
        unsigned v=0;
        while(q<line.size()&&line[q]>='0'&&line[q]<='9'){
            if(q>=p+6)return false;
            v=v*10+line[q++]-'0';
        }
        if(q==p+2)return false;
        auto tail=line.find_first_not_of(" \t\r",q);
        if(tail!=std::string::npos&&line[tail]!='#'&&line[tail]!=';')return false;
        for(auto j=q;j<p+6;j++)v*=10;
        if(v<5000||v>=10000)return false;
        value[k]=v;
        pos[k]=(end==std::string::npos?text.size():end)-line.size()+p;
        len[k]=q-p;
    }
    if(!value[0]||value[0]!=value[1])return false;
    unsigned next=(value[0]+500>10000)?10000:value[0]+500;
    char number[16];
    std::snprintf(number,sizeof number,"%u.%04u",next/10000,next%10000);
    int last=pos[0]>pos[1]?0:1;
    for(int k:{last,1-last})text.replace(pos[k],len[k],number);
    return true;
}
inline int readFile(const std::string& path,std::string& data){
    FILE* f=std::fopen(path.c_str(),"rb");
    if(!f)return errno==ENOENT?0:-1;
    data.resize(32769);
    size_t n=std::fread(data.data(),1,data.size(),f);
    bool ok=n>0&&n<data.size()&&std::feof(f)&&!std::ferror(f);
    std::fclose(f);data.resize(n);return ok?1:-1;
}
inline const char* process(const std::string& root,const std::string& id,int action){
    std::string path=root+"/contents/"+id,source=root+"/config/"+id+"-lib_nx.ini";
    std::string dest=path+"/romfs/monolib/shader/lib_nx.ini";
    std::string data,current;
    int rc=readFile(source,data);
    if(rc!=1)return rc?"Source read error":"Need original INI";
    if(!boost(data))return "Unsupported INI";
    rc=readFile(dest,current);
    if(rc<0)return "Override read error";
    std::string marker=source+".dockperf";
    std::string owned;
    int owner=readFile(marker,owned);
    if(rc){
        if(current!=data||owner!=1||owned!=data)return "Existing mod kept";
        if(action!=2)return "Preset on SD";
        if(std::remove(dest.c_str()))return "Remove failed";
        return std::remove(marker.c_str())?"Check marker":"Preset removed";
    }
    if(action!=1)return "Ready to install";
    if(owner<0||(owner&&owned!=data))return "Check marker";
    for(auto suffix:{std::string("/contents"),"/contents/"+id,"/contents/"+id+"/romfs","/contents/"+id+"/romfs/monolib","/contents/"+id+"/romfs/monolib/shader"}){
        if(mkdir((root+suffix).c_str(),0777)&&errno!=EEXIST)return "Folder error";
    }
    auto create=[&](const std::string& name){
        int fd=::open(name.c_str(),O_WRONLY|O_CREAT|O_EXCL,0666);
        if(fd<0)return false;
        bool ok=::write(fd,data.data(),data.size())==static_cast<ssize_t>(data.size());
        if(::close(fd))ok=false;
        std::string verify;
        if(ok&&readFile(name,verify)==1&&verify==data)return true;
        std::remove(name.c_str());return false;
    };
    if(!owner&&!create(marker))return "Marker failed";
    if(!create(dest))return "Write failed";
    return "Saved / launch game";
}
}
