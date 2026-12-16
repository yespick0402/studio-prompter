#include "layout.hpp"
#include "marker_layout.hpp"
#include <QTextCursor>
#include <QColor>
#include "async_layout.hpp"
#include "document.hpp"
#include <QGuiApplication>
#include <QElapsedTimer>
#include <QThread>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <limits>

using namespace prompter;
using output::Geometry;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
static bool close(double a,double b){return std::abs(a-b)<1e-7;}
static bool sameRows(const Snapshot &a,const Snapshot &b){
    if(a.rows.size()!=b.rows.size()||a.spans.size()!=b.spans.size()||a.width!=b.width||!close(a.contentEnd,b.contentEnd))return false;
    for(qsizetype i=0;i<a.rows.size();++i){
        const auto &x=a.rows[i],&y=b.rows[i];
        if(x.offset!=y.offset||x.length!=y.length||x.y!=y.y||x.height!=y.height||x.enterX!=y.enterX||
           x.blank!=y.blank||x.enter!=y.enter||x.rasterHeight!=y.rasterHeight||x.naturalHeight!=y.naturalHeight||x.raster!=y.raster)return false;
    }
    return true;
}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    try{
        QTextDocument doc;
        QFont font(QStringLiteral("sans-serif"));font.setPixelSize(45);doc.setDefaultFont(font);
        doc.setPlainText(QStringLiteral("첫 줄 ABC\n\n")+QString(140,u'가')+QStringLiteral("\n마지막 줄\n"));
        auto input=captureLayout(doc);
        auto classic=buildLayout(input,1);
        input.outputGeometry=Geometry{};
        auto defaults=buildLayout(input,2);
        check(defaults->width==960&&defaults->height==540&&defaults->margin==60&&defaults->marginRight==60,"historical geometry defaults");
        check(sameRows(*classic,*defaults)&&classic->end==defaults->end,"default geometry byte exact rows and extent");
        for(double p:{0.0,classic->end*.25,classic->end*.75,classic->end}){
            check(defaults->shiftAt(p)==270-p&&defaults->readingY(p)==p&&defaults->anchorAt(p)==classic->anchorAt(p)&&defaults->viewportRange(p)==classic->visibleRange(p-270-150,p+270+150),"default viewport and anchor compatibility");
        }
        auto portrait=input;auto &g=*portrait.outputGeometry;
        g.canvasHeight=1707;g.marginLeft=1000;g.marginRight=2500;g.marginTop=1000;g.marginBottom=2000;
        g.leadPosition=4000;g.startMode="custom";g.startPosition=8000;g.endMode="top";
        auto shaped=buildLayout(portrait,3,960,540,60,defaults);
        check(shaped->width==960&&shaped->height==1707&&shaped->margin==96&&shaped->marginRight==240&&shaped->clipTop()==171&&shaped->clipBottom()==1366,"portrait asymmetric and fixed clip bounds");
        check(shaped->rows.size()>defaults->rows.size()&&shaped->reusedBlocks==0,"horizontal change rewraps without stale cache");
        check(close(shaped->leadY(),682.8)&&close(shaped->startY(),1365.6)&&shaped->endY()==171&&close(shaped->end,shaped->contentEnd+1194.6),"start lead top-end distance");
        check(close(shaped->shiftAt(0),1365.6)&&close(shaped->readingY(0),-682.8)&&shaped->anchorAt(0)==shaped->rows.front().offset,"start below lead clamps logical anchor");
        // Deterministic sub-pixel boundary regression independent of font
        // metrics. 0.3 + delta - delta can round below the exact row.y.
        Snapshot fractional;fractional.height=1707;fractional.input.outputGeometry=g;
        fractional.rows.append(Row{0,1,0.0,0.3});
        fractional.rows.append(Row{1,1,0.3,0.4});
        fractional.rows.append(Row{2,1,0.7,0.0});
        fractional.rows.append(Row{3,1,0.7,1.0});
        fractional.contentEnd=1.7;fractional.end=fractional.scrollEnd(fractional.contentEnd);
        const auto boundary=fractional.positionFor(1);
        check(fractional.anchorAt(boundary)==1,"fractional scroll row boundary exact without inverse cancellation");
        check(fractional.anchorAt(std::nextafter(boundary,-std::numeric_limits<double>::infinity()))==0&&fractional.anchorAt(std::nextafter(boundary,std::numeric_limits<double>::infinity()))==1,"adjacent representable scroll positions not rounded to next row");
        check(fractional.anchorAt(fractional.positionFor(2))==3&&fractional.anchorAt(fractional.positionFor(3))==3,"zero-height shared boundary retains last-row ordering");
        check(fractional.step(boundary,1)==fractional.positionFor(3)&&fractional.step(fractional.positionFor(3),-1)==boundary,"fractional row step uses same scroll domain");
        auto above=fractional;above.input.outputGeometry->startPosition=2000;above.input.outputGeometry->endMode="lead";above.end=above.scrollEnd(above.contentEnd);
        check(above.end==0&&above.positionFor(1)==0&&above.anchorAt(0)==3,"negative scroll offset and fully clamped short document");
        const auto off=shaped->input.blocks[2].offset;
        const auto p=shaped->positionFor(off);
        std::cout<<"OUTPUT_ANCHOR offset="<<off<<" mapped="<<shaped->anchorAt(p)<<" scroll="<<p<<" content_y="<<shaped->rows[shaped->spans[2].first].y<<" reading_y="<<shaped->readingY(p)<<"\n";
        check(shaped->anchorAt(p)==off&&close(shaped->readingY(p),shaped->rows[shaped->spans[2].first].y),"scroll position maps row to lead");
        const auto next=shaped->step(p,1);
        check(next>p&&shaped->step(next,-1)==p&&shaped->step(0,-1)==0&&shaped->step(shaped->end,1)==shaped->end,"row steps and boundaries");
        const auto range=shaped->viewportRange(p,0);
        check(range==shaped->visibleRange(shaped->clipTop()-shaped->shiftAt(p),shaped->clipBottom()-shaped->shiftAt(p)),"visible range shares safe area and scroll shift");
        auto changed=portrait;auto &cg=*changed.outputGeometry;cg.canvasHeight=720;cg.leadPosition=6000;cg.startMode="lead";cg.endMode="lead";cg.marginTop=0;cg.marginBottom=0;
        auto reuse=buildLayout(changed,4,960,540,60,shaped);
        auto fresh=buildLayout(changed,5);
        check(reuse->reusedBlocks==changed.blocks.size()&&sameRows(*reuse,*fresh)&&sameRows(*shaped,*reuse),"vertical-only change reuses exact row cache");
        check(reuse->end==reuse->contentEnd&&reuse->leadY()==reuse->startY(),"linked start tracks lead and preserves content distance");
        const double mid=p+shaped->rowHeightFor(off)*.25;
        const double remapped=remapPosition(*shaped,*reuse,mid,{});
        check(reuse->anchorAt(remapped)==off&&close(remapped,reuse->positionFor(off)+reuse->rowHeightFor(off)*.25),"geometry remap retains row and fraction");
        check(remapPosition(*shaped,*reuse,0,{})==0&&remapPosition(*shaped,*reuse,shaped->end,{})==reuse->end,"remap preserves Home and end");
        auto before=changed;before.outputGeometry->startMode="custom";before.outputGeometry->startPosition=0;
        auto shortStart=buildLayout(before,6);
        check(shortStart->positionFor(0)==0&&shortStart->step(0,-1)==0&&shortStart->step(shortStart->end,1)==shortStart->end,"rows outside scroll bounds clamp");
        auto zero=changed;zero.blocks.clear();
        auto empty=buildLayout(zero,7);
        check(empty->rows.isEmpty()&&empty->contentEnd==0&&empty->end==0,"empty layout no artificial travel");
        auto bad=changed;bad.outputGeometry->marginRight=4001;
        bool rejected=false;try{buildLayout(bad,8);}catch(const std::runtime_error&){rejected=true;}
        check(rejected,"invalid geometry rejected before allocation");
        auto plan=buildLayoutGeometry(portrait,9);
        check(!plan->rasterComplete&&plan->compressedBytes==0&&plan->end==shaped->end&&plan->marginRight==240,"geometry plan carries asymmetric canvas and scroll extent");
        RasterAssembly assembly(plan);
        const auto priority=priorityBlockRange(*plan,p,150);
        check(priority.first<priority.second&&priority.first>=0&&priority.second<=plan->spans.size(),"priority range uses configured viewport");
        assembly.add(rasterizeBlocks(plan,priority.first,priority.second-priority.first));
        auto view=prepareViewportTextures(assembly.view(),p);
        check(view->viewportReady(p)&&view->input.outputGeometry->json()==g.json()&&view->preparedBytes>0,"prepared partial viewport retains geometry");
        for(int i=0;i<plan->spans.size();++i)if(!assembly.blockReady(i))assembly.add(rasterizeBlocks(plan,i,1));
        auto complete=assembly.finish();
        check(sameRows(*complete,*shaped)&&complete->end==shaped->end,"staged asymmetric raster equals full build");
        // Marker source offsets and hidden glyphs use the original shared
        // row geometry. Test real text raster, not just formatting metadata.
        QTextDocument cues;cues.setDefaultFont(font);
        const auto cueText=QStringLiteral("앞 ABC #12 뒤 DEF #003 끝\n#456\n\n")+QString(140,u'가')+QStringLiteral(" #99 끝\n마지막");
        cues.setPlainText(cueText);
        QTextCursor format(&cues);format.setPosition(cueText.indexOf("#12"));format.setPosition(cueText.indexOf("#12")+2,QTextCursor::KeepAnchor);
        QTextCharFormat decorated;decorated.setForeground(QColor("#FFFF0000"));decorated.setBackground(QColor("#FF223344"));decorated.setFontUnderline(true);decorated.setFontStrikeOut(true);format.mergeCharFormat(decorated);
        auto cueInput=captureLayout(cues);cueInput.outputGeometry=g;
        auto visibleCue=buildLayout(cueInput,20);
        const auto firstCue=cueText.indexOf("#12"),onlyCue=cueText.indexOf("#456"),wrappedCue=cueText.indexOf("#99");
        const auto markerPos=visibleCue->markerPositionFor(wrappedCue);
        check(markerPos&&close(*markerPos,visibleCue->rowScrollFor(wrappedCue)-(visibleCue->startY()-visibleCue->leadY()))&&close(*markerPos+visibleCue->shiftAt(*markerPos),visibleCue->startY()),"marker row aligns to custom start instead of lead");
        check(!visibleCue->markerPositionFor(-1)&&!visibleCue->markerPositionFor(cueText.size())&&!visibleCue->markerPositionFor(cueText.indexOf("\n\n")+1),"invalid and blank offsets rejected");
        auto hiddenInput=cueInput;
        for(auto &b:hiddenInput.blocks)b=markers::hiddenBlock(b);
        auto hiddenCue=buildLayout(hiddenInput,21);
        check(markers::sameRowGeometry(*visibleCue,*hiddenCue),"hidden markers preserve exact source row and span geometry");
        check(cues.toPlainText()==cueText&&cueInput.blocks[0].text==hiddenInput.blocks[0].text&&!cueInput.blocks[0].sameRasterContent(hiddenInput.blocks[0]),"hide creates value copy without changing text");
        const auto onlyRow=visibleCue->spans[1].first;
        auto anyInk=[](const QImage &image){if(image.isNull())return false;for(int y=0;y<image.height();++y){const auto *p=reinterpret_cast<const QRgb*>(image.constScanLine(y));for(int x=0;x<image.width();++x)if(p[x]!=0)return true;}return false;};
        check(anyInk(visibleCue->rows[onlyRow].image(960))&&!anyInk(hiddenCue->rows[onlyRow].image(960)),"marker-only line loses every glyph without losing row height");
        bool changedCue=false,ordinaryExact=true;
        const auto index=markers::Index::scan(cueText);
        for(int i=0;i<visibleCue->rows.size();++i){
            const auto &row=visibleCue->rows[i];bool has=false;
            for(const auto &m:index.entries())has|=m.offset<row.offset+row.length&&m.offset+m.length>row.offset;
            if(has)changedCue|=row.raster!=hiddenCue->rows[i].raster;
            else ordinaryExact&=row.raster==hiddenCue->rows[i].raster;
        }
        check(changedCue&&ordinaryExact,"only rows intersecting marker tokens can change pixels");
        const auto &firstBlock=hiddenInput.blocks[0];
        bool covered=true;for(int offset=firstCue;offset<firstCue+3;++offset){
            bool found=false;
            for(const auto &f:firstBlock.formats)if(offset>=firstBlock.offset+f.start&&offset<firstBlock.offset+f.start+f.length)
                found|=f.format.foreground().color().alpha()==0&&f.format.background().color().alpha()==0&&!f.format.fontUnderline()&&!f.format.fontStrikeOut()&&!f.format.fontOverline();
            covered&=found;
        }
        check(covered,"marker crossing style boundaries hides foreground background and decoration");
        QTextDocument plainCue;QFont mono(QStringLiteral("monospace"));mono.setStyleHint(QFont::Monospace);mono.setPixelSize(30);plainCue.setDefaultFont(mono);
        plainCue.setPlainText(QStringLiteral("ABC #12 DEF #34 GHI"));
        const auto one=captureLayout(plainCue);auto masked=one;masked.blocks[0]=markers::hiddenBlock(masked.blocks[0]);
        const auto beforeMask=buildLayout(one,22),afterMask=buildLayout(masked,23);
        check(markers::sameRowGeometry(*beforeMask,*afterMask)&&anyInk(afterMask->rows.front().image(960))&&beforeMask->rows.front().raster!=afterMask->rows.front().raster,"inline multiple markers retain ordinary text and shared geometry");
        check(markers::hiddenBlock(cueInput.blocks.back()).sameContent(cueInput.blocks.back()),"marker-free block exact no-op");
        {
            QTextDocument projectedDoc,referenceDoc;projectedDoc.setDefaultFont(mono);referenceDoc.setDefaultFont(mono);
            const auto markedText=QStringLiteral("😀 ABC #12 DEF #003 끝");
            const auto spoken=QStringLiteral("😀 ABC DEF 끝");
            projectedDoc.setPlainText(markedText);referenceDoc.setPlainText(spoken);
            const auto stylePart=[](QTextDocument &d,const QString &word){
                QTextCursor c(&d);const int at=int(d.toPlainText().indexOf(word));
                c.setPosition(at);c.setPosition(at+int(word.size()),QTextCursor::KeepAnchor);
                QTextCharFormat f;f.setForeground(QColor("#FF2288CC"));f.setFontWeight(700);c.mergeCharFormat(f);
            };
            stylePart(projectedDoc,"DEF");stylePart(referenceDoc,"DEF");
            auto original=captureLayout(projectedDoc),reference=captureLayout(referenceDoc);
            auto projection=markers::projectReadingBlock(original.blocks[0]);
            check(projection.block.text==spoken&&projectedDoc.toPlainText()==markedText,"zero width marker projection preserves authoritative editor text");
            check(projection.projectedBoundary(markedText.indexOf("#12"))==spoken.indexOf("DEF")&&
                projection.projectedBoundary(markedText.indexOf("DEF"))==spoken.indexOf("DEF")&&
                projection.sourceBoundary(spoken.indexOf("DEF"))==markedText.indexOf("#12"),"UTF16 boundary mapping keeps marker anchor with following spoken text");
            check(projection.projectedBoundary(markedText.size())==spoken.size()&&projection.sourceBoundary(spoken.size())==markedText.size(),"source and projection end mapping exact");
            auto p=original;p.blocks[0]=projection.block;
            for(const auto alignment:{Qt::AlignLeft,Qt::AlignHCenter,Qt::AlignRight}){
                p.blocks[0].alignment=alignment;reference.blocks[0].alignment=alignment;
                auto projected=buildLayout(p,101,320,540,30);
                auto expected=buildLayout(reference,102,320,540,30);
                check(sameRows(*projected,*expected),"zero width projection exact marker-free wraps and styled pixels for alignment");
            }
            BlockInput edge;edge.text=QStringLiteral("#1 ABC #2");
            check(markers::projectReadingBlock(edge).block.text=="ABC","edge marker delimiter removal");
            edge.text=QStringLiteral("#12");const auto only=markers::projectReadingBlock(edge);
            check(only.block.text.isEmpty()&&only.sourceLength==3&&only.projectedBoundary(2)==0,"marker-only source retained in mapping");
            edge.text=QStringLiteral("A#1#2B");
            check(markers::projectReadingBlock(edge).block.text=="AB","adjacent inline marker tokens consume no width");
            check(markers::projectReadingBlock(cueInput.blocks.back()).block.sameContent(cueInput.blocks.back()),"projection leaves marker-free block unchanged");
            const auto insertion=[](const QString &source,int at){
                const auto token=markers::readingInsertion(source,at,"007");
                if(!token)return false;
                BlockInput a,b;a.text=source;b.text=source;b.text.insert(at,*token);
                return markers::projectReadingBlock(a).block.text==markers::projectReadingBlock(b).block.text;
            };
            check(insertion("ABC DEF",3)&&insertion("ABC DEF",4)&&insertion("ABC  DEF",4)&&insertion(" ABC",0)&&insertion("ABC ",4),"marker insert preserves exact surrounding body whitespace");
            check(!markers::readingInsertion("ABC123",4,"007")&&!markers::readingInsertion("#123",2,"007"),"unsafe numeric boundary insertion refused");
            std::cout<<"MARKER_ZERO_WIDTH_CORE_PASS source=1 utf16=1 alignment=1 wrap=1 style=1 live=pending\n";
        }
        std::cout<<"MARKER_LAYOUT_CORE_PASS hidden_geometry=1 source_unchanged=1 activation=gated\n";
        auto dualInput=cueInput;dualInput.markerRasters=true;
        auto dual=buildLayout(dualInput,24);
        check(markers::sameRowGeometry(*dual,*visibleCue)&&dual->markerBytes>0,"dual paint retains original shared geometry");
        bool exact=true;qsizetype sparse=0;
        for(int i=0;i<dual->rows.size();++i){
            const auto &r=dual->rows[i];
            exact&=r.raster==visibleCue->rows[i].raster&&r.image(960,true)==hiddenCue->rows[i].image(960);
            sparse+=r.hiddenRaster.size();
            if(!r.markerPaint)exact&=r.hiddenRaster.isEmpty();
        }
        check(exact&&sparse==dual->markerBytes&&dual->compressedBytes==visibleCue->compressedBytes+sparse,"sparse dual raster exact reference and accounting");
        auto dualPlan=buildLayoutGeometry(dualInput,25);RasterAssembly dualAssembly(dualPlan);
        check(!dualPlan->viewportReady(0)&&dualPlan->markerBytes==0,"marker plan cannot publish unpainted viewport");
        for(int i=0;i<dualPlan->spans.size();++i)dualAssembly.add(rasterizeBlocks(dualPlan,i,1));
        auto assembled=prepareViewportTextures(dualAssembly.finish(),0);
        bool stagedExact=markers::sameRowGeometry(*dual,*assembled)&&assembled->markerBytes==sparse;
        for(int i=0;i<dual->rows.size();++i)stagedExact&=dual->rows[i].raster==assembled->rows[i].raster&&dual->rows[i].hiddenRaster==assembled->rows[i].hiddenRaster;
        check(stagedExact&&assembled->preparedBytes<=16ll*1024*1024,"staged marker raster exact and shared prepared budget");
        auto reused=buildLayout(dualInput,26,960,540,60,dual);
        check(reused->reusedBlocks==dualInput.blocks.size()&&reused->markerBytes==sparse,"marker raster retained by exact paragraph reuse");
        auto noMarkers=one;noMarkers.blocks[0].text=QStringLiteral("ABC DEF GHI");noMarkers.blocks[0].formats.clear();
        auto ordinary=buildLayout(noMarkers,27);noMarkers.markerRasters=true;auto ordinaryDual=buildLayout(noMarkers,28);
        check(sameRows(*ordinary,*ordinaryDual)&&ordinaryDual->markerBytes==0&&ordinaryDual->compressedBytes==ordinary->compressedBytes,"marker-free layout no additional raster bytes");
        std::cout<<"MARKER_DUAL_CORE_PASS sparse_bytes="<<sparse<<" total_bytes="<<dual->compressedBytes<<" prepared_bytes="<<assembled->preparedBytes<<"\n";

        // End-to-end opt-in zero-width reading layout with original offsets.
        {
            QTextDocument markedDoc,cleanDoc;markedDoc.setDefaultFont(mono);cleanDoc.setDefaultFont(mono);
            const QString spoken=QStringLiteral("ABC DEF GHI ")+QString(45,u'가')+QStringLiteral(" 끝");
            const QString marked=QStringLiteral("ABC #12 DEF GHI ")+QString(45,u'가')+QStringLiteral(" #99 끝");
            markedDoc.setPlainText(marked+QStringLiteral("\n#007\n마지막"));
            cleanDoc.setPlainText(spoken+QStringLiteral("\n\n마지막"));
            auto mi=captureLayout(markedDoc),ci=captureLayout(cleanDoc);
            mi.markerRasters=true;mi.zeroWidthMarkers=true;
            // A marker-only source line has the same configured blank factor
            // as an intentionally empty reading line for this fixture.
            mi.blocks[1].blankFactor=ci.blocks[1].blankFactor;
            for(auto alignment:{Qt::AlignLeft,Qt::AlignHCenter,Qt::AlignRight}){
                mi.blocks[0].alignment=alignment;ci.blocks[0].alignment=alignment;
                const auto p=buildLayout(mi,201,320,540,30),q=buildLayout(ci,202,320,540,30);
                bool equal=p->rows.size()==q->rows.size()&&p->end==q->end;
                for(int i=0;equal&&i<p->rows.size();++i){
                    const auto &a=p->rows[i],&b=q->rows[i];
                    equal=a.y==b.y&&a.height==b.height&&a.enterX==b.enterX&&a.raster==b.raster;
                }
                check(equal,"projected live engine geometry and exact body pixels match marker-free reference");
                const auto cues=markers::Index::scan(markedDoc.toPlainText());
                for(const auto &m:cues.entries()){
                    const auto pos=p->markerPositionFor(m.offset);
                    bool mapped=false;
                    for(const auto &row:p->rows)if(row.offset<=m.offset&&m.offset<row.offset+row.length)
                        mapped=row.markerLabels.contains("#"+m.number)&&pos.has_value();
                    check(mapped,"projected row source interval and marker jump preserved");
                }
                const auto plan=buildLayoutGeometry(mi,203,320,540,30);
                RasterAssembly assembly(plan);
                for(int i=0;i<plan->spans.size();++i)assembly.add(rasterizeBlocks(plan,i,1));
                const auto staged=assembly.finish();
                check(sameRows(*p,*staged)&&staged->input.blocks[0].text==mi.blocks[0].text,"projected staged raster plan exact and original source retained");
                const auto hd=prepareSharpViewport(p,0,2,true),refHd=prepareSharpViewport(q,0,2,true);
                bool hdEqual=!hd->rows.isEmpty()&&hd->rows.size()==refHd->rows.size();
                for(const auto &row:hd->rows){const auto *other=refHd->find(row.row);hdEqual&=other&&other->origin==row.origin&&other->image==row.image;}
                check(hdEqual,"projected native 2x glyphs exactly equal marker-free reference");
                const auto reuse=buildLayout(mi,204,320,540,30,p);
                check(sameRows(*p,*reuse)&&reuse->reusedBlocks==mi.blocks.size(),"projected incremental reuse preserves geometry and pixels");
            }
            std::cout<<"MARKER_PROJECTED_ENGINE_PASS source=1 jump=1 geometry=1 staged=1 sharp=1 reuse=1 live=pending\n";
        }
        // Large actual asynchronous priority build, bounded reference width.
        QTextDocument large;large.setDefaultFont(font);
        QString text;for(int i=0;i<320;++i)text+=QString(300,u'가')+QStringLiteral(" ABC\n");
        large.setPlainText(text);
        auto li=captureLayout(large);li.outputGeometry=g;
        AsyncLayout worker;QElapsedTimer elapsed;elapsed.start();
        worker.start(li,10,{},true,-1);
        std::optional<LayoutResult> final;bool coherent=false;
        while(elapsed.elapsed()<90000&&!final){
            if(auto early=worker.takeViewport())coherent|=early->generation==10&&early->viewportReady(0)&&early->marginRight==240;
            final=worker.poll();if(!final)QThread::msleep(2);
        }
        check(final&&final->snapshot&&final->error.isEmpty()&&final->snapshot->rasterComplete,"large async geometry build completes");
        check(final->snapshot->input.outputGeometry->json()==g.json()&&final->snapshot->viewportReady(0)&&final->snapshot->viewportReady(final->snapshot->end),"large async snapshot retains geometry and bounds");
        std::cout<<"OUTPUT_LAYOUT_METRIC units="<<text.size()<<" rows="<<final->snapshot->rows.size()<<" build_ms="<<final->milliseconds<<" observed_early="<<coherent<<"\n";
        // Actual asynchronous priority path with sparse cues in a 100k document.
        QString sparseText;for(int i=0;i<320;++i)sparseText+=QString(300,u'가')+(i%32==0?QStringLiteral(" #42\n"):QStringLiteral(" ABC\n"));
        large.setPlainText(sparseText);
        auto sparseInput=captureLayout(large);sparseInput.outputGeometry=g;sparseInput.markerRasters=true;
        elapsed.restart();worker.start(sparseInput,29,{},true,-1);std::optional<LayoutResult> sparseFinal;bool earlyHidden=false;
        while(elapsed.elapsed()<90000&&!sparseFinal){
            if(auto early=worker.takeViewport()){
                if(early->generation!=29||!early->viewportReady(0)||early->preparedBytes>16ll*1024*1024)throw std::runtime_error("published sparse priority viewport incoherent");
                const auto range=early->viewportRange(0,150);
                for(int i=range.first;i<range.second;++i)if(early->rows[i].markerPaint)
                    earlyHidden|=!early->rows[i].hiddenRaster.isEmpty();
            }
            sparseFinal=worker.poll();if(!sparseFinal)QThread::msleep(2);
        }
        check(sparseFinal&&sparseFinal->snapshot&&sparseFinal->error.isEmpty()&&sparseFinal->snapshot->rasterComplete,"100k sparse marker asynchronous build completes");
        const auto sparseSnap=sparseFinal->snapshot;int markedRows=0;qsizetype markerTotal=0;
        for(const auto &r:sparseSnap->rows){if(r.markerPaint)++markedRows;markerTotal+=r.hiddenRaster.size();}
        check(markedRows>=10&&markedRows<=30&&markerTotal==sparseSnap->markerBytes&&markerTotal>0&&sparseSnap->compressedBytes<128ll*1024*1024,"100k sparse marker rows and bounded cache");
        std::cout<<"MARKER_SPARSE_PERF units="<<sparseText.size()<<" marked_rows="<<markedRows<<" marker_bytes="<<markerTotal<<" total_bytes="<<sparseSnap->compressedBytes<<" worker_ms="<<sparseFinal->milliseconds<<" marker_free_worker_ms="<<final->milliseconds<<" marker_free_total_bytes="<<final->snapshot->compressedBytes<<" observed_early_hidden="<<earlyHidden<<"\n";
        {
            QTextDocument sharpDoc;sharpDoc.setDefaultFont(font);
            sharpDoc.setPlainText(QStringLiteral("#42\nABC 한글\nthird line"));
            auto si=captureLayout(sharpDoc);si.markerRasters=true;
            const auto src=buildLayout(si,90);
            check(outputRasterScale(1,1)==1&&outputRasterScale(2,1)==2&&outputRasterScale(1,2)==2&&
                  outputRasterScale(2.67,1)==3&&outputRasterScale(4,1)==4&&outputRasterScale(10,1)==4,"output scale uses logical fit and actual DPI with bounded density");
            const auto high=prepareSharpViewport(src,0,2,false);
            const auto hidden=prepareSharpViewport(src,0,2,true);
            const auto *row=high->find(1),*cue=hidden->find(0);
            check(row&&row->origin.x()+row->image.width()<=src->width*2&&row->origin.y()+row->image.height()<=src->rows[1].rasterHeight*2,"native 2x image lies within logical row extent");
            const auto enlarged=src->rows[1].image(src->width).scaled(src->width*2,src->rows[1].rasterHeight*2,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            check(row->image!=enlarged.copy(QRect(row->origin,row->image.size())),"high density glyphs rerendered rather than enlarged 1x pixels");
            const auto four=prepareSharpViewport(src,0,4,false);
            const auto *fourRow=four->find(1);
            check(fourRow&&fourRow->image.width()>row->image.width()&&four->bytes<=32ll*1024*1024,"4x raster increases actual glyph pixel density within budget");
            bool visibleCue=false,hiddenCue=false;
            if(const auto *r=high->find(0))for(int y=0;y<r->image.height();++y)for(int x=0;x<r->image.width();++x)visibleCue|=qAlpha(r->image.pixel(x,y))>0;
            if(cue)for(int y=0;y<cue->image.height();++y)for(int x=0;x<cue->image.width();++x)hiddenCue|=qAlpha(cue->image.pixel(x,y))>0;
            check(cue&&visibleCue&&!hiddenCue,"high density hidden marker keeps row but removes cue pixels");
            check(high->source==src&&high->bytes<=32ll*1024*1024&&prepareSharpViewport(src,0,4,false,nullptr,0)->rows.isEmpty(),"high density cache shares immutable geometry and respects budget");
            std::atomic_bool cancel{true};bool cancelled=false;
            try{prepareSharpViewport(src,0,2,false,&cancel);}catch(const LayoutCancelled&){cancelled=true;}
            check(cancelled,"high density worker cancellation");
            std::cout<<"SHARP_VIEWPORT_PASS\n";
        }
        std::cout<<"OUTPUT_LAYOUT_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"OUTPUT_LAYOUT_FAIL "<<e.what()<<"\n";return 1;}
}
