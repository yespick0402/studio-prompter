#include "layout.hpp"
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
        std::cout<<"OUTPUT_LAYOUT_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"OUTPUT_LAYOUT_FAIL "<<e.what()<<"\n";return 1;}
}
