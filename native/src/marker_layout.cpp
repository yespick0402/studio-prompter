#include "marker_layout.hpp"
#include <QBrush>
#include <QPen>
#include <stdexcept>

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
