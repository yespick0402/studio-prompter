#include "layout.hpp"
#include "document.hpp"
#include <QTextBlock>
#include <QTextLayout>
#include <QPainter>
#include <QFontMetricsF>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace prompter {
int Snapshot::anchorAt(double y) const {
    if(rows.isEmpty())return 0;
    auto it=std::upper_bound(rows.cbegin(),rows.cend(),y,[](double p,const Row &r){return p<r.y;});
    return it==rows.cbegin()?rows.front().offset:(--it)->offset;
}
double Snapshot::positionFor(int offset) const{
    if(rows.isEmpty())return 0;
    auto it=std::upper_bound(rows.cbegin(),rows.cend(),offset,[](int p,const Row &r){return p<r.offset;});
    return it==rows.cbegin()?rows.front().y:(--it)->y;
}
double Snapshot::step(double y,int direction) const {
    if(direction>0){for(const auto &r:rows)if(r.y>y+0.01)return r.y;return end;}
    for(auto it=rows.crbegin();it!=rows.crend();++it)if(it->y<y-0.01)return it->y;
    return 0;
}
SnapshotPtr buildLayout(const QTextDocument &doc,quint64 generation,int width,int height,int margin){
    if(width<320||width>4096||height<180||height>2160||margin<0||margin*2>=width)throw std::runtime_error("invalid canvas");
    auto out=std::make_shared<Snapshot>(); out->width=width;out->height=height;out->generation=generation;
    QFont base=doc.defaultFont(); if(base.pixelSize()<=0 && base.pointSizeF()<=0)base.setPixelSize(45);
    double y=0;qsizetype bytes=0;const double avail=width-2*margin;
    for(QTextBlock b=doc.begin();b.isValid();b=b.next()){
        const QString text=b.text(); const bool hasBreak=b.next().isValid();
        if(text.trimmed().isEmpty()){
            QFont emptyFont=base;
            const QFont f=b.charFormat().font();if(f.pixelSize()>0||f.pointSizeF()>0)emptyFont=f;
            double h=QFontMetricsF(emptyFont).height()*rowFactor(b)*blankFactor(b);
            out->rows.append(Row{b.position(),int(text.size()),y,h,double(margin),true,hasBreak,{}});y+=h;continue;
        }
        QTextLayout layout(text,base);
        QTextOption option;option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);layout.setTextOption(option);
        QList<QTextLayout::FormatRange> formats;
        for(auto it=b.begin();!it.atEnd();++it){auto f=it.fragment();if(f.isValid()){QTextLayout::FormatRange range;range.start=f.position()-b.position();range.length=f.length();range.format=f.charFormat();formats.append(range);}}
        layout.setFormats(formats);
        layout.beginLayout();
        for(;;){auto line=layout.createLine();if(!line.isValid())break;
            line.setLineWidth(avail);
            double x=margin;const double natural=line.naturalTextWidth();
            auto align=b.blockFormat().alignment();
            if(align.testFlag(Qt::AlignHCenter))x+=std::max(0.0,(avail-natural)/2.0);
            else if(align.testFlag(Qt::AlignRight))x+=std::max(0.0,avail-natural);
            line.setPosition(QPointF(x,0));
            // Keep the glyph image independent of inter-line spacing.
            const int imageH=std::max(1,int(std::ceil(line.height()))+4);
            bytes+=qsizetype(width)*imageH*4;
            if(bytes>256ll*1024*1024)throw std::runtime_error("layout row cache limit; previous snapshot retained");
            QImage image(width,imageH,QImage::Format_ARGB32_Premultiplied);
            if(image.isNull())throw std::runtime_error("row image allocation failed");
            image.fill(Qt::transparent);
            QPainter p(&image);p.setRenderHint(QPainter::TextAntialiasing);p.setPen(Qt::white);
            line.draw(&p,QPointF(0,0));p.end();
            double h=std::max(1.0,line.height()*rowFactor(b));
            const bool last=line.textStart()+line.textLength()>=text.size();
            out->rows.append(Row{b.position()+line.textStart(),line.textLength(),y,h,std::clamp(x+natural+3,0.0,double(width-24)),false,last&&hasBreak,std::move(image)});
            y+=h;
        }
        layout.endLayout();
    }
    out->end=std::max(0.0,y);
    out->enterImage=QImage(24,24,QImage::Format_ARGB32_Premultiplied);out->enterImage.fill(Qt::transparent);
    QPainter mark(&out->enterImage);QFont f=base;f.setPixelSize(19);mark.setFont(f);mark.setPen(QColor("#82aaff"));mark.drawText(out->enterImage.rect(),Qt::AlignCenter,QStringLiteral("↵"));mark.end();
    return out;
}
}
