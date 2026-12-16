#include <chrono>
#include "layout.hpp"
#include "document.hpp"
#include "marker_layout.hpp"
#include <QTextBlock>
#include <QPainter>
#include <QFontMetricsF>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <array>
#include <QtEndian>
#include <future>
#include <thread>

namespace prompter {
bool BlockInput::sameContent(const BlockInput &b) const {
    if(text!=b.text||emptyFont!=b.emptyFont||alignment!=b.alignment||rowFactor!=b.rowFactor||blankFactor!=b.blankFactor||enter!=b.enter||formats.size()!=b.formats.size())return false;
    for(qsizetype i=0;i<formats.size();++i){const auto &a=formats[i],&f=b.formats[i];if(a.start!=f.start||a.length!=f.length||a.format!=f.format)return false;}
    return true;
}
bool BlockInput::sameRasterContent(const BlockInput &b) const {
    // Vertical paragraph/blank spacing cannot affect QTextLayout's horizontal
    // shape, line breaks or line.draw() in our independent per-line raster.
    if(text!=b.text||emptyFont!=b.emptyFont||alignment!=b.alignment||enter!=b.enter||formats.size()!=b.formats.size())return false;
    for(qsizetype i=0;i<formats.size();++i){const auto &a=formats[i],&f=b.formats[i];if(a.start!=f.start||a.length!=f.length||a.format!=f.format)return false;}
    return true;
}
LayoutInput captureLayout(const QTextDocument &doc){
    if(doc.characterCount()>1000001)throw std::runtime_error("engine lab document limit: 1000000 UTF-16 units");
    LayoutInput in;in.font=doc.defaultFont();const double globalBlank=prompter::blankFactor(doc);
    for(QTextBlock b=doc.begin();b.isValid();b=b.next()){
        BlockInput p;p.offset=b.position();p.text=b.text();p.emptyFont=b.charFormat().font().resolve(in.font);p.enter=b.next().isValid();
        p.alignment=b.blockFormat().alignment();p.rowFactor=prompter::rowFactor(b);p.blankFactor=p.text.trimmed().isEmpty()?globalBlank:DefaultBlankFactor;
        for(auto it=b.begin();!it.atEnd();++it){auto f=it.fragment();if(f.isValid()){QTextLayout::FormatRange r;r.start=f.position()-b.position();r.length=f.length();r.format=f.charFormat();p.formats.append(r);}}
        in.blocks.append(std::move(p));
    }
    return in;
}
QByteArray packRowImage(const QImage &image,bool compact){
    if(image.isNull()||image.format()!=QImage::Format_ARGB32_Premultiplied||image.bytesPerLine()!=qsizetype(image.width())*4||image.sizeInBytes()>32ll*1024*1024)
        throw std::runtime_error("invalid row raster");
    // For ordinary single-color text, each alpha maps to one exact premultiplied
    // ARGB value. Do not approximate RGB, antialiasing, or translucent text.
    // Conflicting colors at one alpha use the full 32-bit path.
    if(compact){
        constexpr qsizetype paletteBytes=256*sizeof(QRgb);
        std::array<QRgb,256> palette{};
        std::array<bool,256> seen{};
        const qsizetype n=qsizetype(image.width())*image.height();
        QByteArray indexed(paletteBytes+n,Qt::Uninitialized);
        auto *dst=reinterpret_cast<uchar*>(indexed.data()+paletteBytes);
        const auto *src=reinterpret_cast<const QRgb*>(image.constBits());
        bool exact=true;
        for(qsizetype i=0;i<n;++i){
            const QRgb pixel=src[i];const auto a=uchar(qAlpha(pixel));dst[i]=a;
            if(seen[a]){if(palette[a]!=pixel){exact=false;break;}}
            else {palette[a]=pixel;seen[a]=true;}
        }
        if(exact){
            std::memcpy(indexed.data(),palette.data(),paletteBytes);
            auto packed=qCompress(reinterpret_cast<const uchar*>(indexed.constData()),indexed.size(),1);
            if(packed.isEmpty())throw std::runtime_error("indexed row compression failed");
            packed.prepend('A');return packed;
        }
    }
    auto packed=qCompress(image.constBits(),image.sizeInBytes(),1);
    if(packed.isEmpty())throw std::runtime_error("row compression failed");
    packed.prepend('R');return packed;
}
// Crop only fully transparent margins. Keep two transparent pixels where
// available so linear texture filtering at glyph edges remains unchanged.
// C wraps the existing exact A/R codec, with big-endian x,y,width,height.
QByteArray packLayoutRowImage(const QImage &image,bool compact,bool crop){
    if(!compact||!crop||image.isNull()||image.format()!=QImage::Format_ARGB32_Premultiplied||image.sizeInBytes()>32ll*1024*1024)
        return packRowImage(image,compact);
    int left=image.width(),right=-1,top=image.height(),bottom=-1;
    for(int y=0;y<image.height();++y){
        const auto *p=reinterpret_cast<const QRgb*>(image.constScanLine(y));
        int lo=0;while(lo<image.width()&&p[lo]==0)++lo;
        if(lo==image.width())continue;
        int hi=image.width()-1;while(hi>lo&&p[hi]==0)--hi;
        left=std::min(left,lo);right=std::max(right,hi);top=std::min(top,y);bottom=y;
    }
    if(right<left||bottom<top)return packRowImage(image,compact);
    left=std::max(0,left-2);top=std::max(0,top-2);
    right=std::min(image.width()-1,right+2);bottom=std::min(image.height()-1,bottom+2);
    const int w=right-left+1,h=bottom-top+1;
    if(qint64(w)*h*4>qint64(image.width())*image.height()*3)return packRowImage(image,compact);
    auto inner=packRowImage(image.copy(left,top,w,h),compact);
    QByteArray packed(17,Qt::Uninitialized);packed[0]='C';
    auto *dst=reinterpret_cast<uchar*>(packed.data()+1);
    qToBigEndian<quint32>(quint32(left),dst);qToBigEndian<quint32>(quint32(top),dst+4);
    qToBigEndian<quint32>(quint32(w),dst+8);qToBigEndian<quint32>(quint32(h),dst+12);
    packed.append(inner);return packed;
}
QImage Row::textureImage(int width,QPoint &origin,bool hide) const{
    if(hide&&markerPaint){Row alternate;alternate.rasterHeight=rasterHeight;alternate.raster=hiddenRaster;return alternate.textureImage(width,origin);}
    origin=QPoint();
    if(raster.size()>=22&&raster[0]=='C'){
        if(width<=0||width>4096||rasterHeight<=0||qint64(width)*rasterHeight*4>32ll*1024*1024)return {};
        const auto *header=reinterpret_cast<const uchar*>(raster.constData()+1);
        const quint32 x=qFromBigEndian<quint32>(header),y=qFromBigEndian<quint32>(header+4),
            w=qFromBigEndian<quint32>(header+8),h=qFromBigEndian<quint32>(header+12);
        if(!w||!h||quint64(x)+w>quint64(width)||quint64(y)+h>quint64(rasterHeight)||(raster[17]!='A'&&raster[17]!='R'))return {};
        Row inner;inner.rasterHeight=int(h);inner.raster=raster.mid(17);
        auto image=inner.image(int(w));if(image.isNull())return {};
        origin=QPoint(int(x),int(y));return image;
    }
    return image(width);
}
QImage Row::image(int width,bool hide) const{
    if(hide&&markerPaint){Row alternate;alternate.rasterHeight=rasterHeight;alternate.raster=hiddenRaster;return alternate.image(width);}
    if(!raster.isEmpty()&&raster[0]=='C'){
        if(raster.size()<22)return {};
        QPoint origin;const auto cropped=textureImage(width,origin);if(cropped.isNull())return {};
        QImage result(width,rasterHeight,QImage::Format_ARGB32_Premultiplied);if(result.isNull())return {};
        result.fill(Qt::transparent);
        // Raw copy: no conversion, blending or rounding.
        for(int y=0;y<cropped.height();++y)std::memcpy(result.scanLine(origin.y()+y)+origin.x()*4,cropped.constScanLine(y),size_t(cropped.width())*4);
        return result;
    }
    if(raster.size()<5||rasterHeight<=0||width<=0||width>4096)return {};
    const qint64 pixels=qint64(width)*rasterHeight;
    if(pixels<=0||pixels*4>32ll*1024*1024)return {};
    constexpr qsizetype paletteBytes=256*sizeof(QRgb);
    const bool indexed=raster[0]=='A';
    if(!indexed&&raster[0]!='R')return {};
    const qsizetype size=indexed?paletteBytes+pixels:pixels*4;
    const auto *packed=reinterpret_cast<const uchar*>(raster.constData()+1);
    // qCompress's 4-byte uncompressed-size header must agree with row geometry.
    if(qFromBigEndian<quint32>(packed)!=quint32(size))return {};
    const auto data=qUncompress(packed,raster.size()-1);
    if(data.size()!=size)return {};
    QImage img(width,rasterHeight,QImage::Format_ARGB32_Premultiplied);
    if(img.isNull())return {};
    if(!indexed)std::memcpy(img.bits(),data.constData(),size_t(data.size()));
    else{
        std::array<QRgb,256> palette{};std::memcpy(palette.data(),data.constData(),paletteBytes);
        const auto *src=reinterpret_cast<const uchar*>(data.constData()+paletteBytes);
        auto *dst=reinterpret_cast<QRgb*>(img.bits());
        for(qsizetype i=0;i<pixels;++i)dst[i]=palette[src[i]];
    }
    return img;
}
static int rowForOffset(const Snapshot &s,int offset){
    auto it=std::upper_bound(s.rows.cbegin(),s.rows.cend(),offset,[](int p,const Row &r){return p<r.offset;});
    return it==s.rows.cbegin()?0:int(it-s.rows.cbegin()-1);
}
double Snapshot::leadY()const{return input.outputGeometry?height*(input.outputGeometry->leadPosition/10000.0):height/2.0;}
double Snapshot::startY()const{
    const auto &g=input.outputGeometry;
    return g&&g->startMode=="custom"?height*(g->startPosition/10000.0):leadY();
}
double Snapshot::clipTop()const{return input.outputGeometry?output::Geometry::marginPixels(height,input.outputGeometry->marginTop):0;}
double Snapshot::clipBottom()const{return input.outputGeometry?height-output::Geometry::marginPixels(height,input.outputGeometry->marginBottom):height;}
double Snapshot::endY()const{return input.outputGeometry&&input.outputGeometry->endMode=="top"?clipTop():leadY();}
double Snapshot::scrollEnd(double totalContentHeight)const{
    // For an empty zero-height layout, no synthetic travel is introduced.
    if(totalContentHeight<=0)return 0;
    return std::max(0.0,totalContentHeight+(startY()-endY()));
}
std::pair<int,int> Snapshot::viewportRange(double position,double prefetch)const{
    const double shift=shiftAt(position);
    return visibleRange(clipTop()-shift-prefetch,clipBottom()-shift+prefetch);
}
int Snapshot::anchorAt(double y) const {
    if(rows.isEmpty())return 0;
    // Compare in the exact same scroll-coordinate domain as positionFor.
    // Inverting a fractional start/lead offset can round just below a
    // row boundary (and select its predecessor). No epsilon or snapping:
    // distinct representable positions retain their ordering.
    const double delta=startY()-leadY();
    auto it=std::upper_bound(rows.cbegin(),rows.cend(),y,[delta](double p,const Row &r){return p<r.y+delta;});
    return it==rows.cbegin()?rows.front().offset:(--it)->offset;
}
double Snapshot::rowScrollFor(int offset) const{return rows.isEmpty()?0:scrollForContentY(rows[rowForOffset(*this,offset)].y);}
double Snapshot::positionFor(int offset) const{return std::clamp(rowScrollFor(offset),0.0,end);}
std::optional<double> Snapshot::markerPositionFor(int offset) const{
    if(rows.isEmpty()||offset<0)return {};
    const auto &row=rows[rowForOffset(*this,offset)];
    if((row.blank&&row.markerLabels.isEmpty())||offset<row.offset||qint64(offset)>=qint64(row.offset)+row.length)return {};
    return std::clamp(row.y,0.0,end);
}
double Snapshot::rowHeightFor(int offset) const{return rows.isEmpty()?0:rows[rowForOffset(*this,offset)].height;}
double Snapshot::step(double y,int direction) const {
    const double delta=startY()-leadY();
    if(direction>0){auto it=std::upper_bound(rows.cbegin(),rows.cend(),y+0.01,[delta](double p,const Row &r){return p<r.y+delta;});return it==rows.cend()?end:std::clamp(scrollForContentY(it->y),0.0,end);}
    auto it=std::lower_bound(rows.cbegin(),rows.cend(),y-0.01,[delta](const Row &r,double p){return r.y+delta<p;});
    return it==rows.cbegin()?0:std::clamp(scrollForContentY((--it)->y),0.0,end);
}
std::pair<int,int> Snapshot::visibleRange(double top,double bottom) const {
    auto lo=std::lower_bound(rows.cbegin(),rows.cend(),top-std::max(maxRasterHeight,24.0),[](const Row &r,double p){return r.y<p;});
    auto hi=std::upper_bound(lo,rows.cend(),bottom,[](double p,const Row &r){return p<r.y;});
    return {int(lo-rows.cbegin()),int(hi-rows.cbegin())};
}
bool Snapshot::viewportReady(double position,double margin) const{
    if(!std::isfinite(position)||!std::isfinite(margin)||margin<0)return false;
    if(rasterComplete)return true;
    const auto range=viewportRange(position,margin);
    for(int i=range.first;i<range.second;++i)if(!rows[i].blank&&(rows[i].raster.isEmpty()||(rows[i].markerPaint&&rows[i].hiddenRaster.isEmpty())))return false;
    return true;
}
const PreparedRow *Snapshot::preparedTexture(int row,bool hide) const{
    const auto &prepared=hide&&row>=0&&row<rows.size()&&rows[row].markerPaint?preparedHiddenRows:preparedRows;
    auto it=std::lower_bound(prepared.cbegin(),prepared.cend(),row,[](const PreparedRow &r,int i){return r.row<i;});
    return it!=prepared.cend()&&it->row==row?&*it:nullptr;
}
SnapshotPtr prepareViewportTextures(SnapshotPtr snapshot,double position,const std::atomic_bool *cancel,qsizetype byteLimit){
    if(!snapshot||!std::isfinite(position)||byteLimit<0)throw std::runtime_error("invalid viewport texture preparation");
    using Clock=std::chrono::steady_clock;
    const auto start=Clock::now();
    auto next=std::make_shared<Snapshot>(*snapshot);
    next->preparedRows.clear();next->preparedHiddenRows.clear();next->preparedBytes=0;
    const auto range=next->viewportRange(position,150);
    const qsizetype limit=std::min<qsizetype>(byteLimit,16ll*1024*1024);
    for(int i=range.first;i<range.second;++i){
        if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();
        const auto &r=next->rows[i];if(r.raster.isEmpty())continue;
        // One shared budget for both paint variants; ordinary rows decode once.
        auto prepare=[&](bool hidden){
            if(r.paintBytes(hidden).isEmpty()||qint64(next->width)*r.rasterHeight*4>limit-next->preparedBytes)return;
            QPoint origin;auto image=r.textureImage(next->width,origin,hidden);
            if(image.isNull())throw std::runtime_error("viewport raster decode failed");
            const qsizetype bytes=image.sizeInBytes();
            if(bytes>limit-next->preparedBytes)return;
            next->preparedBytes+=bytes;
            (hidden?next->preparedHiddenRows:next->preparedRows).append(PreparedRow{i,origin,std::move(image)});
        };
        prepare(false);if(r.markerPaint)prepare(true);
    }
    if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();
    next->preparationMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    return next;
}
int outputRasterScale(double logicalScale,double dpr){
    const double pixels=logicalScale*dpr;
    if(!std::isfinite(pixels)||pixels<=1.01)return 1;
    return int(std::ceil(std::min(4.0,pixels)));
}
const PreparedRow *SharpViewport::find(int row)const{
    const auto it=std::lower_bound(rows.cbegin(),rows.cend(),row,[](const PreparedRow &r,int i){return r.row<i;});
    return it!=rows.cend()&&it->row==row?&*it:nullptr;
}
SharpViewportPtr prepareSharpViewport(SnapshotPtr source,double pos,int scale,bool hide,const std::atomic_bool *cancel,qsizetype byteLimit){
    if(!source||!std::isfinite(pos)||scale<2||scale>4||byteLimit<0)
        throw std::runtime_error("invalid sharp viewport request");
    const auto checkCancel=[&]{if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();};
    auto result=std::make_shared<SharpViewport>();
    result->source=source;result->scale=scale;result->hide=hide;
    const auto visible=source->viewportRange(pos,0);
    const auto ahead=source->viewportRange(pos,source->height+150);
    result->first=ahead.first;result->last=ahead.second;
    const qsizetype limit=std::min<qsizetype>(byteLimit,32ll*1024*1024);
    // Visible rows first, then forward/backward lookahead. Reconstruct the
    // authoritative logical QTextLayout, draw at higher physical resolution,
    // and verify the line boundaries before accepting any high-density image.
    auto renderRange=[&](int lo,int hi){
        if(lo>=hi)return;
        auto it=std::lower_bound(source->spans.cbegin(),source->spans.cend(),lo,
            [](const BlockSpan &s,int i){return s.first+s.count<=i;});
        for(;it!=source->spans.cend()&&it->first<hi;++it){
            checkCancel();
            const auto &span=*it;const auto &original=source->input.blocks[it-source->spans.cbegin()];
            std::optional<markers::ReadingProjection> projection;
            if(source->input.zeroWidthMarkers&&original.text.contains(u'#')&&!markers::Index::scan(original.text).entries().isEmpty())
                projection=markers::projectReadingBlock(original);
            const auto &b=projection?projection->block:original;
            if(b.text.trimmed().isEmpty())continue;
            QFont base=source->input.font;if(base.pixelSize()<=0&&base.pointSizeF()<=0)base.setPixelSize(45);
            QTextLayout layout(b.text,base);QTextOption option;option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);layout.setTextOption(option);
            layout.setFormats(hide&&source->input.markerRasters&&!source->input.zeroWidthMarkers&&b.text.contains(u'#')?markers::hiddenBlock(b).formats:b.formats);
            layout.beginLayout();
            const double avail=source->width-source->margin-source->marginRight;
            for(int j=0;j<span.count;++j){
                checkCancel();auto line=layout.createLine();if(!line.isValid())throw std::runtime_error("sharp row missing");
                line.setLineWidth(avail);const int i=span.first+j;const auto &r=source->rows[i];
                // Hidden marker styling has already been geometry-checked in
                // the shared layout. Preserve its exact row origin/metrics.
                double x=source->margin;const double natural=line.naturalTextWidth();
                if(b.alignment.testFlag(Qt::AlignHCenter))x+=std::max(0.0,(avail-natural)/2.0);
                else if(b.alignment.testFlag(Qt::AlignRight))x+=std::max(0.0,avail-natural);
                line.setPosition(QPointF(x,0));
                const int sourceStart=projection?projection->sourceBoundary(line.textStart()):line.textStart();
                const int sourceEnd=projection?projection->sourceBoundary(line.textStart()+line.textLength()):line.textStart()+line.textLength();
                if(original.offset+sourceStart!=r.offset||sourceEnd-sourceStart!=r.length||line.height()!=r.naturalHeight||
                    std::clamp(x+natural+3,0.0,double(source->width-24))!=r.enterX)
                    throw std::runtime_error("sharp row geometry mismatch");
                if(i<lo||i>=hi||r.blank)continue;
                const qint64 w=qint64(source->width)*scale,h=qint64(r.rasterHeight)*scale,bytes=w*h*4;
                if(w<=0||h<=0||w>4096||h>4096||bytes>16ll*1024*1024||result->bytes>=limit)continue;
                QImage image(int(w),int(h),QImage::Format_ARGB32_Premultiplied);
                if(image.isNull())continue;
                image.fill(Qt::transparent);QPainter painter(&image);
                painter.setRenderHint(QPainter::TextAntialiasing);painter.setPen(Qt::white);
                painter.scale(scale,scale);line.draw(&painter,QPointF());painter.end();
                // Crop only transparent borders, keeping the physical-pixel
                // origin and a filtering gutter. No resize or color conversion.
                int left=image.width(),right=-1,top=image.height(),bottom=-1;
                for(int y=0;y<image.height();++y){
                    const auto *p=reinterpret_cast<const QRgb*>(image.constScanLine(y));
                    int lo=0;while(lo<image.width()&&p[lo]==0)++lo;
                    if(lo==image.width())continue;
                    int hi=image.width()-1;while(hi>lo&&p[hi]==0)--hi;
                    left=std::min(left,lo);right=std::max(right,hi);top=std::min(top,y);bottom=y;
                }
                QPoint origin;
                if(right<left||bottom<top){image=QImage(1,1,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);}
                else{
                    const int pad=2*scale;
                    left=std::max(0,left-pad);top=std::max(0,top-pad);
                    right=std::min(image.width()-1,right+pad);bottom=std::min(image.height()-1,bottom+pad);
                    origin=QPoint(left,top);image=image.copy(left,top,right-left+1,bottom-top+1);
                }
                if(image.isNull()||image.sizeInBytes()>limit-result->bytes)continue;
                result->bytes+=image.sizeInBytes();result->rows.append(PreparedRow{i,origin,std::move(image)});
            }
            if(layout.createLine().isValid())throw std::runtime_error("extra sharp row");
            layout.endLayout();
        }
    };
    renderRange(visible.first,visible.second);
    renderRange(visible.second,ahead.second);
    renderRange(ahead.first,visible.first);
    checkCancel();
    std::sort(result->rows.begin(),result->rows.end(),[](const PreparedRow &a,const PreparedRow &b){return a.row<b.row;});
    return result;
}
int mapOffset(int offset,const QVector<TextEdit> &edits){
    qint64 pos=std::max(0,offset);
    for(const auto &e:edits){
        if(e.removed==e.added||pos<e.at)continue; // equal-length edits preserve the relative logical offset
        if(pos>=qint64(e.at)+e.removed)pos+=qint64(e.added)-e.removed;
        else pos=qint64(e.at)+std::min<qint64>(pos-e.at,e.added);
    }
    return int(std::clamp<qint64>(pos,0,std::numeric_limits<int>::max()));
}
double remapPosition(const Snapshot &old,const Snapshot &next,double current,const QVector<TextEdit> &edits){
    if(current<=0)return 0;
    if(current>=old.end)return next.end;
    const int oldAnchor=old.anchorAt(current),anchor=mapOffset(oldAnchor,edits);
    const double oldHeight=old.rowHeightFor(oldAnchor);
    const double fraction=oldHeight>0?std::clamp((current-old.rowScrollFor(oldAnchor))/oldHeight,0.0,1.0):0;
    return std::clamp(next.rowScrollFor(anchor)+fraction*next.rowHeightFor(anchor),0.0,next.end);
}
RasterPolicy chooseRasterPolicy(int blocks,unsigned logicalCpus,int laneLimit){
    // Reserve at least one logical CPU for GUI/render on low-core hosts.
    // At five or more reserve at least two; never exceed four raster lanes.
    // Avoid subtracting from an unsigned zero/unknown CPU count.
    const unsigned reserve=logicalCpus>=5?2u:1u;
    const unsigned available=logicalCpus>reserve?logicalCpus-reserve:1u;
    int lanes=int(std::min(4u,available));
    lanes=std::min(lanes,std::clamp(laneLimit,1,4));
    if(blocks<256)lanes=1;
    else if(blocks<1024)lanes=std::min(lanes,2);
    // Keep the existing 64-paragraph wave bound. Three lanes use 21
    // blocks instead of leaving a quarter of the wave unused.
    return {lanes,std::min(32,64/lanes)};
}
namespace {
void resolveCanvas(const LayoutInput &input,int &width,int &height,int &left,int &right){
    right=left;
    if(input.outputGeometry){
        const auto &g=*input.outputGeometry;
        if(!g.valid())throw std::runtime_error("invalid output geometry");
        width=output::Geometry::Width;height=g.canvasHeight;
        left=output::Geometry::marginPixels(width,g.marginLeft);
        right=output::Geometry::marginPixels(width,g.marginRight);
    }
    if(width<320||width>4096||height<180||height>2160||left<0||right<0||qint64(left)+right>=width)
        throw std::runtime_error("invalid canvas");
}
}
SnapshotPtr buildLayout(LayoutInput input,quint64 generation,int width,int height,int margin,SnapshotPtr previous,const std::atomic_bool *cancel,bool compactRaster,bool parallelRaster,bool croppedRaster,bool rasterizeRows,int laneLimit){
    int right=margin;resolveCanvas(input,width,height,margin,right);
    auto checkCancel=[&]{if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();};
    checkCancel();
    auto out=std::make_shared<Snapshot>();out->width=width;out->height=height;out->margin=margin;out->marginRight=right;out->generation=generation;out->compactRaster=compactRaster;out->croppedRaster=croppedRaster;out->rasterComplete=rasterizeRows;
    QFont base=input.font;if(base.pixelSize()<=0&&base.pointSizeF()<=0)base.setPixelSize(45);
    out->input=std::move(input);
    double y=0;const double avail=width-margin-right;
    const bool reusable=previous&&previous->rasterComplete==rasterizeRows&&previous->input.markerRasters==out->input.markerRasters&&previous->input.zeroWidthMarkers==out->input.zeroWidthMarkers&&previous->compactRaster==compactRaster&&previous->croppedRaster==croppedRaster&&previous->width==width&&previous->margin==margin&&previous->marginRight==right&&previous->input.font==out->input.font&&previous->spans.size()==previous->input.blocks.size();
    const int n=int(out->input.blocks.size()),m=reusable?int(previous->input.blocks.size()):0;
    int prefix=0,suffix=0;
    if(reusable){
        while(prefix<std::min(n,m)&&out->input.blocks[prefix].sameContent(previous->input.blocks[prefix])){checkCancel();++prefix;}
        while(suffix<std::min(n,m)-prefix&&out->input.blocks[n-1-suffix].sameContent(previous->input.blocks[m-1-suffix])){checkCancel();++suffix;}
    }
    auto append=[&](Row r){
        if(!r.raster.isEmpty()){const bool cropped=r.raster[0]=='C';if(cropped)++out->croppedRows;const char mode=cropped?r.raster[17]:r.raster[0];if(mode=='A')++out->compactRows;else ++out->rawRows;}
        out->markerBytes+=r.hiddenRaster.size();out->compressedBytes+=r.raster.size()+r.hiddenRaster.size();out->rawBytes+=qsizetype(width)*r.rasterHeight*4*(r.markerPaint?2:1);
        out->maxRasterHeight=std::max(out->maxRasterHeight,double(r.rasterHeight));
        if(out->compressedBytes>128ll*1024*1024||out->rows.size()>=250000)throw std::runtime_error("engine lab cache/row limit; previous layout retained");
        out->rows.append(std::move(r));
    };
    // Full restyles invalidate the old font/cache. For a large fresh build use
    // bounded adaptive lanes, with at most 64 paragraphs per wave.
    // Qt value data only; each lane owns its own QTextLayout and QImage.
    // Keep meaningful incremental reuse serial and never publish partially built snapshots.
    // A whole foreground replacement normally preserves the default QFont,
    // so the old snapshot is compatible even though every ink raster changed.
    // The previous policy forced this expensive case down one serial lane.
    // Only bypass reuse if EVERY nonblank block is invalidated and there are
    // enough ink blocks to justify two lanes. Blank geometry is cheap to redo.
    // A single still-reusable ink block keeps the normal incremental path.
    // Never recolor antialiased pixels or infer glyph coverage from a palette.
    const auto policy=chooseRasterPolicy(n,std::thread::hardware_concurrency(),laneLimit);
    // A fresh geometry-only plan is also independent per paragraph.
    // Reuse the same bounded waves and ordered merge; never parallelize
    // the compatible incremental or vertical-only paths.
    const bool canParallel=parallelRaster&&policy.lanes>1;
    bool bulkInkInvalidated=false;
    if(canParallel&&reusable&&n==m){
        int changedInk=0;bool hasReusableInk=false;
        for(int i=0;i<n;++i){
            checkCancel();
            const auto &b=out->input.blocks[i];
            if(b.text.trimmed().isEmpty())continue;
            if(b.sameRasterContent(previous->input.blocks[i])){hasReusableInk=true;break;}
            ++changedInk;
        }
        bulkInkInvalidated=!hasReusableInk&&changedInk>=256;
    }
    const bool parallel=canParallel&&(!reusable||bulkInkInvalidated);
    if(parallel){
        const int batch=policy.batchBlocks;out->parallelBatchBlocks=batch;
        const auto &blocks=std::as_const(out->input.blocks);
        auto slice=[&](int lo,int hi){
            LayoutInput part;part.font=out->input.font;part.outputGeometry=out->input.outputGeometry;part.markerRasters=out->input.markerRasters;part.zeroWidthMarkers=out->input.zeroWidthMarkers;part.blocks.reserve(hi-lo);
            for(int i=lo;i<hi;++i)part.blocks.append(blocks[i]);
            return part;
        };
        auto buildPart=[=](LayoutInput part){return buildLayout(std::move(part),generation,width,height,margin,{},cancel,compactRaster,false,croppedRaster,rasterizeRows);};
        auto merge=[&](const Snapshot &part){
            for(const auto &span:part.spans){
                checkCancel();const int first=int(out->rows.size());const double startY=y;
                for(int i=span.first;i<span.first+span.count;++i){
                    checkCancel();Row row=part.rows[i];row.y=y;const double h=row.height;append(std::move(row));y+=h;
                }
                out->spans.append(BlockSpan{first,int(out->rows.size())-first,startY,y-startY});
            }
        };
        for(int lo=0;lo<n;lo+=batch*policy.lanes){
            checkCancel();const int count=std::min(policy.lanes,(n-lo+batch-1)/batch);
            std::array<std::future<SnapshotPtr>,4> tasks;
            int actualLanes=1;
            for(int k=1;k<count;++k){
                checkCancel();const int start=lo+k*batch,end=std::min(n,start+batch);
                // Only thread launch failure gets serial fallback. Worker
                // exceptions and cancellation must still propagate.
                try{tasks[k]=std::async(std::launch::async,buildPart,slice(start,end));++actualLanes;}
                catch(const std::system_error&){}
            }
            for(int k=0;k<count;++k){
                checkCancel();const int start=lo+k*batch,end=std::min(n,start+batch);
                auto part=tasks[k].valid()?tasks[k].get():buildPart(slice(start,end));
                // Merge in document order, including absolute Y accumulation.
                if(part->compressedBytes>128ll*1024*1024-out->compressedBytes)
                    throw std::runtime_error("engine lab cache limit; previous layout retained");
                merge(*part);
            }
            if(actualLanes>1){++out->parallelBatches;out->parallelLanes=std::max(out->parallelLanes,actualLanes);}
        }
    }else for(int bi=0;bi<n;++bi){
        checkCancel();const auto &b=out->input.blocks[bi];
        const int first=int(out->rows.size());const double startY=y;
        int reuse=-1;
        if(reusable){
            if(bi<prefix)reuse=bi;
            else if(bi>=n-suffix)reuse=m-(n-bi);
            else if(n==m&&b.sameContent(previous->input.blocks[bi]))reuse=bi;
        }
        bool geometryOnly=false;
        if(reuse<0&&reusable&&n==m&&b.sameRasterContent(previous->input.blocks[bi])){
            reuse=bi;geometryOnly=true;
        }
        if(reuse>=0){
            const auto &span=previous->spans[reuse];const int delta=b.offset-previous->input.blocks[reuse].offset;
            for(int i=span.first;i<span.first+span.count;++i){
                checkCancel();Row r=previous->rows[i];r.offset+=delta;
                if(geometryOnly){
                    r.y=y;
                    r.height=r.blank?r.naturalHeight*b.rowFactor*b.blankFactor:std::max(1.0,r.naturalHeight*b.rowFactor);
                    y+=r.height;
                }else{
                    // Re-accumulate in the same row order as a fresh build.
                    r.y=y;y+=r.height;
                }
                append(std::move(r));
            }
            ++out->reusedBlocks;if(geometryOnly)++out->geometryReuseBlocks;
        }else{
            // Only marker-bearing blocks need a projection. Keep the
            // original block in Snapshot::input for all source navigation.
            const auto projectedIndex=out->input.zeroWidthMarkers&&b.text.contains(u'#')?markers::Index::scan(b.text):markers::Index{};
            std::optional<markers::ReadingProjection> projection;
            if(!projectedIndex.entries().isEmpty())projection=markers::projectReadingBlock(b);
            const auto &reading=projection?projection->block:b;
            qsizetype cue=0;
            const auto labelsFor=[&](int sourceEnd){
                QString labels;int extra=0;
                const auto &entries=projectedIndex.entries();
                while(cue<entries.size()&&entries[cue].offset<sourceEnd){
                    const auto &m=entries[cue++];
                    const QString label=QStringLiteral("#")+m.number.left(24)+(m.number.size()>24?QStringLiteral("…"):QString());
                    if(labels.size()+label.size()+1<=96){if(!labels.isEmpty())labels+=u' ';labels+=label;}
                    else ++extra;
                }
                if(extra)labels+=QStringLiteral(" +%1").arg(extra);
                return labels;
            };
            if(reading.text.trimmed().isEmpty()){
                // A marker-only paragraph is a blank reading row, but
                // retains the full source interval and a jumpable annotation.
                const double naturalHeight=QFontMetricsF(base).height();
                const double h=naturalHeight*b.rowFactor*b.blankFactor;
                Row row{b.offset,int(b.text.size()),y,h,double(margin),true,b.enter,0,{},naturalHeight};
                row.markerLabels=labelsFor(int(b.text.size()));append(std::move(row));y+=h;
            }else{
            QTextLayout layout(reading.text,base);QTextOption option;option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);layout.setTextOption(option);
            layout.setFormats(reading.formats);layout.beginLayout();
            // Scan only opted-in paragraphs containing '#'. The original layout
            // stays authoritative; the hidden paint layout must match each row.
            const auto index=out->input.markerRasters&&!out->input.zeroWidthMarkers&&b.text.contains(u'#')?markers::Index::scan(b.text):markers::Index{};
            const auto &entries=index.entries();qsizetype marker=0;
            std::unique_ptr<QTextLayout> hidden;
            if(rasterizeRows&&!entries.isEmpty()){
                hidden=std::make_unique<QTextLayout>(b.text,base);
                hidden->setTextOption(option);hidden->setFormats(markers::hiddenBlock(b).formats);hidden->beginLayout();
            }
            for(;;){
                checkCancel();auto line=layout.createLine();if(!line.isValid())break;
                line.setLineWidth(avail);
                double x=margin;const double natural=line.naturalTextWidth();
                if(b.alignment.testFlag(Qt::AlignHCenter))x+=std::max(0.0,(avail-natural)/2.0);
                else if(b.alignment.testFlag(Qt::AlignRight))x+=std::max(0.0,avail-natural);
                line.setPosition(QPointF(x,0));
                const int imageH=std::max(1,int(std::ceil(line.height()))+4);
                if(qint64(width)*imageH*4>32ll*1024*1024)throw std::runtime_error("row image limit");
                const int begin=line.textStart(),end=begin+line.textLength();
                while(marker<entries.size()&&entries[marker].offset+entries[marker].length<=begin)++marker;
                const bool marked=marker<entries.size()&&entries[marker].offset<end;
                QTextLine hiddenLine;
                if(hidden){
                    hiddenLine=hidden->createLine();
                    if(!hiddenLine.isValid())throw std::runtime_error("marker hidden row missing");
                    hiddenLine.setLineWidth(avail);hiddenLine.setPosition(QPointF(x,0));
                    if(hiddenLine.textStart()!=begin||hiddenLine.textLength()!=line.textLength()||
                        hiddenLine.height()!=line.height()||hiddenLine.ascent()!=line.ascent()||
                        hiddenLine.descent()!=line.descent()||hiddenLine.naturalTextWidth()!=natural||
                        hiddenLine.horizontalAdvance()!=line.horizontalAdvance())
                        throw std::runtime_error("marker hidden geometry mismatch; previous layout retained");
                    // Check cursor positions around each affected UTF-16 token;
                    // ordinary text must not be shifted by paint run boundaries.
                    for(qsizetype j=marker;j<entries.size()&&entries[j].offset<end;++j){
                        const int lo=std::max(begin,entries[j].offset),hi=std::min(end,entries[j].offset+entries[j].length);
                        if(line.cursorToX(lo)!=hiddenLine.cursorToX(lo)||line.cursorToX(hi)!=hiddenLine.cursorToX(hi))
                            throw std::runtime_error("marker hidden anchor mismatch; previous layout retained");
                    }
                }
                auto paint=[&](const QTextLine &value){
                    QImage image(width,imageH,QImage::Format_ARGB32_Premultiplied);
                    if(image.isNull())throw std::runtime_error("row image allocation failed");
                    image.fill(Qt::transparent);
                    QPainter p(&image);p.setRenderHint(QPainter::TextAntialiasing);p.setPen(Qt::white);value.draw(&p,QPointF(0,0));p.end();
                    return packLayoutRowImage(image,compactRaster,croppedRaster);
                };
                QByteArray packed,alternate;
                if(rasterizeRows){packed=paint(line);if(marked)alternate=paint(hiddenLine);}
                const double h=std::max(1.0,line.height()*b.rowFactor);
                const bool last=end>=reading.text.size();
                const int sourceStart=projection?projection->sourceBoundary(begin):begin;
                const int sourceEnd=projection?projection->sourceBoundary(end):end;
                Row row{b.offset+sourceStart,sourceEnd-sourceStart,y,h,std::clamp(x+natural+3,0.0,double(width-24)),false,last&&b.enter,imageH,std::move(packed),line.height()};
                row.markerPaint=marked;row.hiddenRaster=std::move(alternate);
                row.markerLabels=labelsFor(sourceEnd);append(std::move(row));
                y+=h;
            }
            layout.endLayout();
            if(hidden){if(hidden->createLine().isValid())throw std::runtime_error("extra marker hidden row");hidden->endLayout();}
            }
        }
        out->spans.append(BlockSpan{first,int(out->rows.size())-first,startY,y-startY});
    }
    checkCancel();out->contentEnd=std::max(0.0,y);out->end=out->scrollEnd(out->contentEnd);
    out->enterImage=QImage(24,24,QImage::Format_ARGB32_Premultiplied);out->enterImage.fill(Qt::transparent);
    QPainter mark(&out->enterImage);QFont f=base;f.setPixelSize(19);mark.setFont(f);mark.setPen(QColor("#82aaff"));mark.drawText(out->enterImage.rect(),Qt::AlignCenter,QStringLiteral("↵"));mark.end();
    return out;
}
SnapshotPtr buildLayoutGeometry(LayoutInput input,quint64 generation,int width,int height,int margin,const std::atomic_bool *cancel){
    // The hosted macOS same-input geometry benchmark regressed from
    // 48.4ms serial to 396.6ms parallel. Keep this cheap planning pass
    // serial on macOS; independent raster waves retain their lane policy.
#if defined(Q_OS_MACOS)
    constexpr bool parallelPlan=false;
#else
    constexpr bool parallelPlan=true;
#endif
    return buildLayout(std::move(input),generation,width,height,margin,{},cancel,true,parallelPlan,true,false);
}
SnapshotPtr reuseForegroundGeometry(const LayoutInput &input,quint64 generation,SnapshotPtr previous,int width,int height,int margin,const std::atomic_bool *cancel){
    auto checkCancel=[&]{if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();};
    checkCancel();
    int right=margin;resolveCanvas(input,width,height,margin,right);
    if(!previous||!previous->rasterComplete||previous->width!=width||previous->margin!=margin||previous->marginRight!=right||
       !previous->compactRaster||!previous->croppedRaster||previous->input.markerRasters!=input.markerRasters||previous->input.zeroWidthMarkers!=input.zeroWidthMarkers||previous->input.font!=input.font||previous->input.blocks.size()!=input.blocks.size()||
       previous->spans.size()!=input.blocks.size())return {};
    bool changed=false;
    for(qsizetype i=0;i<input.blocks.size();++i){
        checkCancel();const auto &a=input.blocks[i],&b=previous->input.blocks[i];
        // Merging projected format runs can depend on foreground equality.
        // Re-plan marked paragraphs instead of assuming paint-only metrics.
        if(input.zeroWidthMarkers&&a.text.contains(u'#')&&!markers::Index::scan(a.text).entries().isEmpty())return {};
        if(a.offset!=b.offset||a.text!=b.text||a.emptyFont!=b.emptyFont||a.alignment!=b.alignment||a.rowFactor!=b.rowFactor||
           a.blankFactor!=b.blankFactor||a.enter!=b.enter||a.formats.size()!=b.formats.size())return {};
        for(qsizetype j=0;j<a.formats.size();++j){
            checkCancel();const auto &x=a.formats[j],&y=b.formats[j];
            if(x.start!=y.start||x.length!=y.length)return {};
            if(x.format==y.format)continue;
            auto xGeometry=x.format,yGeometry=y.format;
            xGeometry.clearProperty(QTextFormat::ForegroundBrush);yGeometry.clearProperty(QTextFormat::ForegroundBrush);
            if(xGeometry!=yGeometry)return {};
            changed=true;
        }
    }
    if(!changed)return {};
    // Reuse only exact layout metrics. Never reuse/recolor old pixels or
    // carry over prepared texture data. All new batches still compare
    // their independently shaped row metrics to this immutable plan.
    auto out=std::make_shared<Snapshot>();out->width=width;out->height=height;out->margin=margin;out->marginRight=right;
    out->generation=generation;out->rasterComplete=false;out->input=input;out->spans=previous->spans;
    out->contentEnd=previous->contentEnd;out->end=out->scrollEnd(out->contentEnd);out->maxRasterHeight=previous->maxRasterHeight;out->rawBytes=previous->rawBytes;
    out->enterImage=previous->enterImage;out->rows.reserve(previous->rows.size());
    for(const auto &row:previous->rows){
        checkCancel();Row geometry=row;geometry.raster.clear();geometry.hiddenRaster.clear();out->rows.append(std::move(geometry));
    }
    out->planReuseBlocks=int(input.blocks.size());checkCancel();return out;
}
std::pair<int,int> priorityBlockRange(const Snapshot &geometry,double position,double prefetch){
    if(geometry.spans.isEmpty())return {0,0};
    if(!std::isfinite(position)||!std::isfinite(prefetch)||prefetch<0)throw std::runtime_error("invalid raster priority");
    position=std::clamp(position,0.0,geometry.end);
    const auto range=geometry.viewportRange(position,prefetch);
    if(range.first>=range.second)return {0,0};
    const auto &spans=geometry.spans;
    auto owner=[&](int row){
        auto it=std::upper_bound(spans.cbegin(),spans.cend(),row,[](int i,const BlockSpan &s){return i<s.first;});
        if(it==spans.cbegin())return 0;
        return int(it-spans.cbegin()-1);
    };
    return {owner(range.first),owner(range.second-1)+1};
}
RasterBatch rasterizeBlocks(SnapshotPtr geometry,int firstBlock,int blockCount,const std::atomic_bool *cancel){
    if(!geometry||geometry->rasterComplete||firstBlock<0||blockCount<=0||qint64(firstBlock)+blockCount>geometry->spans.size())
        throw std::runtime_error("invalid raster batch range");
    LayoutInput input;input.font=geometry->input.font;input.outputGeometry=geometry->input.outputGeometry;input.markerRasters=geometry->input.markerRasters;input.zeroWidthMarkers=geometry->input.zeroWidthMarkers;input.blocks.reserve(blockCount);
    for(int i=firstBlock;i<firstBlock+blockCount;++i){
        if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();
        input.blocks.append(geometry->input.blocks[i]);
    }
    auto part=buildLayout(std::move(input),geometry->generation,geometry->width,geometry->height,geometry->margin,{},cancel,geometry->compactRaster,false,geometry->croppedRaster);
    RasterBatch batch;batch.geometry=std::move(geometry);batch.firstBlock=firstBlock;batch.blockCount=blockCount;batch.rasters.reserve(part->rows.size());
    for(int i=0;i<blockCount;++i){
        const auto &a=batch.geometry->spans[firstBlock+i],&b=part->spans[i];
        if(a.count!=b.count)throw std::runtime_error("raster plan row count mismatch");
        for(int j=0;j<a.count;++j){
            if(cancel&&cancel->load(std::memory_order_relaxed))throw LayoutCancelled();
            const auto &x=batch.geometry->rows[a.first+j],&y=part->rows[b.first+j];
            // Absolute Y is accumulated only in the whole plan, not in a slice.
            if(x.offset!=y.offset||x.length!=y.length||x.height!=y.height||x.enterX!=y.enterX||
               x.blank!=y.blank||x.enter!=y.enter||x.rasterHeight!=y.rasterHeight||x.naturalHeight!=y.naturalHeight||x.markerPaint!=y.markerPaint||x.markerLabels!=y.markerLabels||y.markerPaint==y.hiddenRaster.isEmpty()||
               (y.blank?!y.raster.isEmpty():y.raster.isEmpty()))
                throw std::runtime_error("raster plan row metrics mismatch");
            if(y.markerPaint)batch.hiddenRasters.insert(int(batch.rasters.size()),y.hiddenRaster);
            batch.rasters.append(y.raster);
        }
    }
    return batch;
}
RasterAssembly::RasterAssembly(SnapshotPtr geometry):geometry_(std::move(geometry)){
    if(!geometry_||geometry_->rasterComplete||geometry_->compressedBytes!=0||geometry_->spans.size()!=geometry_->input.blocks.size())
        throw std::runtime_error("invalid geometry plan");
    work_=std::make_shared<Snapshot>(*geometry_);
    ready_.resize(geometry_->spans.size());ready_.fill(0);
}
void RasterAssembly::add(RasterBatch batch){
    if(!work_||batch.geometry!=geometry_||batch.firstBlock<0||batch.blockCount<=0||qint64(batch.firstBlock)+batch.blockCount>ready_.size())
        throw std::runtime_error("wrong raster plan or batch range");
    qsizetype rowCount=0,bytes=0,markerBytes=0,markerRows=0;
    for(int i=batch.firstBlock;i<batch.firstBlock+batch.blockCount;++i){
        if(ready_[i])throw std::runtime_error("duplicate raster batch");
        const auto &span=geometry_->spans[i];
        for(int j=0;j<span.count;++j){
            if(rowCount>=batch.rasters.size())throw std::runtime_error("short raster batch");
            const auto &row=geometry_->rows[span.first+j];const auto &raster=batch.rasters[rowCount++];
            if(row.blank?!raster.isEmpty():raster.size()<5)throw std::runtime_error("missing raster batch pixels");
            if(!raster.isEmpty()&&raster[0]=='C'&&raster.size()<22)throw std::runtime_error("short cropped batch pixels");
            const auto hidden=batch.hiddenRasters.constFind(int(rowCount-1));
            if(row.markerPaint){if(hidden==batch.hiddenRasters.cend()||hidden->size()<5||((*hidden)[0]=='C'&&hidden->size()<22))throw std::runtime_error("missing marker batch pixels");++markerRows;markerBytes+=hidden->size();bytes+=hidden->size();}
            else if(hidden!=batch.hiddenRasters.cend())throw std::runtime_error("unexpected marker batch pixels");
            bytes+=raster.size();
            if(bytes>128ll*1024*1024-work_->compressedBytes)throw std::runtime_error("assembled raster cache limit");
        }
    }
    if(rowCount!=batch.rasters.size()||markerRows!=batch.hiddenRasters.size())throw std::runtime_error("long raster batch");
    qsizetype cursor=0;
    for(int i=batch.firstBlock;i<batch.firstBlock+batch.blockCount;++i){
        const auto &span=geometry_->spans[i];
        for(int j=0;j<span.count;++j){
            auto &row=work_->rows[span.first+j];if(row.markerPaint)row.hiddenRaster=batch.hiddenRasters.take(int(cursor));row.raster=std::move(batch.rasters[cursor++]);
            if(!row.raster.isEmpty()){
                const bool cropped=row.raster[0]=='C';if(cropped)++work_->croppedRows;
                if((cropped?row.raster[17]:row.raster[0])=='A')++work_->compactRows;else ++work_->rawRows;
            }
        }
        ready_[i]=1;++readyBlocks_;
    }
    work_->compressedBytes+=bytes;work_->markerBytes+=markerBytes;
}
SnapshotPtr RasterAssembly::view() const{
    if(!work_)throw std::runtime_error("finished raster assembly");
    // QVector/QByteArray implicit sharing: subsequent worker writes detach
    // row storage; the GUI and render threads only see immutable values.
    return std::make_shared<const Snapshot>(*work_);
}
SnapshotPtr RasterAssembly::finish(){
    if(!complete())throw std::runtime_error("incomplete raster assembly");
    work_->rasterComplete=true;
    SnapshotPtr result=std::move(work_);return result;
}
SnapshotPtr buildLayout(const QTextDocument &doc,quint64 generation,int width,int height,int margin){return buildLayout(captureLayout(doc),generation,width,height,margin);}
}
