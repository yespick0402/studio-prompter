#include "marker_layout.hpp"
#include <QBrush>
#include <QPen>
#include <stdexcept>
#include <algorithm>

namespace prompter::markers {
BlockInput hiddenBlock(const BlockInput &source){
    if(!source.text.contains(u'#'))return source;
    const auto index=Index::scan(source.text);
    if(index.entries().isEmpty())return source;
    // Captured format runs are ordered, nonoverlapping UTF-16 ranges.
    // Preserve their exact boundaries outside markers; split at token edges
    // and synthesize default-format gaps only inside hidden spans.
    const int n=int(source.text.size());
    int end=0;
    for(const auto &f:source.formats){
        if(f.start<end||f.length<=0||qint64(f.start)+f.length>n)
            throw std::runtime_error("invalid marker format ranges");
        end=f.start+f.length;
    }
    BlockInput result=source;result.formats.clear();
    qsizetype fi=0,mi=0;
    const auto &entries=index.entries();
    for(int pos=0;pos<n;){
        while(fi<source.formats.size()&&source.formats[fi].start+source.formats[fi].length<=pos)++fi;
        while(mi<entries.size()&&entries[mi].offset+entries[mi].length<=pos)++mi;
        const bool hasFormat=fi<source.formats.size()&&source.formats[fi].start<=pos;
        const bool hidden=mi<entries.size()&&entries[mi].offset<=pos;
        int next=n;
        if(fi<source.formats.size()){
            const auto &f=source.formats[fi];next=std::min(next,hasFormat?f.start+f.length:f.start);
        }
        if(mi<entries.size()){
            const auto &m=entries[mi];next=std::min(next,hidden?m.offset+m.length:m.offset);
        }
        if(next<=pos)throw std::runtime_error("invalid marker paint interval");
        if(hasFormat||hidden){
            QTextLayout::FormatRange f;
            if(hasFormat)f=source.formats[fi];
            f.start=pos;f.length=next-pos;
            if(hidden){
                f.format.setForeground(QBrush(Qt::transparent));
                f.format.setBackground(QBrush(Qt::transparent));
                f.format.setFontUnderline(false);f.format.setUnderlineStyle(QTextCharFormat::NoUnderline);
                f.format.setFontStrikeOut(false);f.format.setFontOverline(false);
                f.format.setTextOutline(QPen(Qt::NoPen));
            }
            result.formats.append(std::move(f));
        }
        pos=next;
    }
    return result;
}
int ReadingProjection::sourceBoundary(int projected)const{
    if(projected<0||projected>sourceUnits.size())throw std::out_of_range("projected boundary");
    return projected==0?0:projected==sourceUnits.size()?sourceLength:sourceUnits[projected-1]+1;
}
int ReadingProjection::projectedBoundary(int source)const{
    if(source<0||source>sourceLength)throw std::out_of_range("source boundary");
    return int(std::lower_bound(sourceUnits.cbegin(),sourceUnits.cend(),source)-sourceUnits.cbegin());
}
ReadingProjection projectReadingBlock(const BlockInput &source){
    ReadingProjection result;result.block=source;result.sourceLength=int(source.text.size());
    const int n=result.sourceLength;
    const auto index=source.text.contains(u'#')?Index::scan(source.text):Index{};
    QVector<bool> omit(n,false);
    for(const auto &m:index.entries())
        for(int i=m.offset;i<m.offset+m.length;++i)omit[i]=true;
    // Keep one separating space between spoken words; drop one delimiter
    // at an edge. Do not normalize unrelated whitespace.
    for(const auto &m:index.entries()){
        const int left=m.offset-1,right=m.offset+m.length;
        if(left>=0&&right<n&&source.text[left]==u' '&&source.text[right]==u' ')omit[right]=true;
        else if(left<0&&right<n&&source.text[right]==u' ')omit[right]=true;
        else if(right==n&&left>=0&&source.text[left]==u' ')omit[left]=true;
    }
    result.block.text.clear();result.block.formats.clear();result.sourceUnits.reserve(n);
    for(int i=0;i<n;++i)if(!omit[i]){result.sourceUnits.append(i);result.block.text.append(source.text[i]);}
    int end=0;
    for(const auto &f:source.formats){
        if(f.start<end||f.length<=0||qint64(f.start)+f.length>n)throw std::runtime_error("invalid projected format ranges");
        end=f.start+f.length;
        const int first=result.projectedBoundary(f.start),last=result.projectedBoundary(end);
        if(last<=first)continue;
        auto mapped=f;mapped.start=first;mapped.length=last-first;
        if(!result.block.formats.isEmpty()){
            auto &previous=result.block.formats.last();
            if(previous.start+previous.length==mapped.start&&previous.format==mapped.format){
                previous.length+=mapped.length;continue;
            }
        }
        result.block.formats.append(std::move(mapped));
    }
    if(index.entries().isEmpty())result.block=source;
    return result;
}
bool sameRowGeometry(const Snapshot &a,const Snapshot &b){
    if(a.width!=b.width||a.height!=b.height||a.margin!=b.margin||a.marginRight!=b.marginRight||
       a.end!=b.end||a.contentEnd!=b.contentEnd||a.rows.size()!=b.rows.size()||a.spans.size()!=b.spans.size())return false;
    for(qsizetype i=0;i<a.rows.size();++i){
        const auto &x=a.rows[i],&y=b.rows[i];
        if(x.offset!=y.offset||x.length!=y.length||x.y!=y.y||x.height!=y.height||x.enterX!=y.enterX||x.blank!=y.blank||x.enter!=y.enter||x.rasterHeight!=y.rasterHeight||x.naturalHeight!=y.naturalHeight)return false;
    }
    for(qsizetype i=0;i<a.spans.size();++i){
        const auto &x=a.spans[i],&y=b.spans[i];if(x.first!=y.first||x.count!=y.count||x.y!=y.y||x.height!=y.height)return false;
    }
    return true;
}
}
