#include "async_layout.hpp"
#include <algorithm>
#include <limits>
#include <thread>
namespace prompter {
namespace {
// Keep proven incremental and geometry-only paths for compatible small edits.
bool usePriority(const LayoutInput &input,const SnapshotPtr &previous,const std::atomic_bool &cancel){
    const int n=int(input.blocks.size());
    if(n<256)return false;
    // Partial previous geometry is safe for logical anchors but cannot be
    // used as a complete raster reuse source. Rebuild the latest revision.
    if(!previous||!previous->rasterComplete||input.font!=previous->input.font)return true;
    const int m=int(previous->input.blocks.size());
    if(n!=m)return n>m*2;
    int ink=0;
    for(int i=0;i<n;++i){
        if(cancel.load(std::memory_order_relaxed))throw LayoutCancelled();
        const auto &b=input.blocks[i];
        if(b.text.trimmed().isEmpty())continue;
        if(b.sameRasterContent(previous->input.blocks[i]))return false;
        ++ink;
    }
    return ink>=256;
}
}
void AsyncLayout::start(LayoutInput input,quint64 generation,SnapshotPtr previous,bool allowPriority,int anchor){
    if(busy())throw std::logic_error("layout worker already active");
    cancel_=std::make_shared<std::atomic_bool>(false);
    priority_=std::make_shared<PriorityState>();priority_->anchor.store(anchor,std::memory_order_relaxed);
    job_=std::async(std::launch::async,[input=std::move(input),generation,previous=std::move(previous),token=cancel_,state=priority_,allowPriority]() mutable {
        using Clock=std::chrono::steady_clock;
        const auto start=Clock::now();
        LayoutResult result;result.generation=generation;
        try{
            if(!allowPriority||!usePriority(input,previous,*token)){
                result.snapshot=buildLayout(std::move(input),generation,960,540,60,std::move(previous),token.get());
            }else{
                auto plan=buildLayoutGeometry(std::move(input),generation,960,540,60,token.get());
                const double geometryMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                double urgentRasterMs=0;
                RasterAssembly assembly(plan);
                const int n=int(plan->spans.size());
                SnapshotPtr lastView;
                auto checkCancel=[&]{if(token->load(std::memory_order_relaxed))throw LayoutCancelled();};
                auto position=[&]{
                    const int offset=state->anchor.load(std::memory_order_relaxed);
                    return offset==std::numeric_limits<int>::max()?plan->end:plan->positionFor(offset);
                };
                auto missing=[&](int lo,int hi){
                    for(int i=lo;i<hi;++i)if(!assembly.blockReady(i)){
                        int end=i+1;while(end<hi&&end-i<32&&!assembly.blockReady(end))++end;
                        return std::make_pair(i,end);
                    }
                    return std::make_pair(hi,hi);
                };
                auto build=[&](std::pair<int,int> range){return rasterizeBlocks(plan,range.first,range.second-range.first,token.get());};
                while(!assembly.complete()){
                    checkCancel();
                    const double pos=position();
                    // First fill only the actual scene graph range. The wider
                    // prefetch band is filled next, not on the first-frame path.
                    const auto visible=priorityBlockRange(*plan,pos,150);
                    const auto urgent=missing(visible.first,visible.second);
                    if(urgent.first<urgent.second){
                        const auto begin=Clock::now();assembly.add(build(urgent));
                        urgentRasterMs+=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();continue;
                    }
                    auto publish=[&]{
                        auto view=std::make_shared<Snapshot>(*prepareViewportTextures(assembly.view(),pos,token.get()));
                        view->priorityGeometryMs=geometryMs;view->priorityRasterMs=urgentRasterMs;
                        lastView=view;
                        if(!lastView->viewportReady(pos))throw std::runtime_error("priority raster incomplete");
                        checkCancel();std::lock_guard<std::mutex> lock(state->mutex);state->viewport=lastView;
                    };
                    if(!lastView||!lastView->viewportReady(pos))publish();
                    if(assembly.complete())break;
                    const auto priority=priorityBlockRange(*plan,pos);
                    const auto ahead=missing(priority.first,priority.second);
                    if(ahead.first<ahead.second){assembly.add(build(ahead));continue;}
                    if(!lastView->viewportReady(pos,540))publish();
                    if(assembly.complete())break;
                    // Prefer nearest unready blocks on either side; the two
                    // lanes are bounded and join before any next priority check.
                    const auto right=missing(priority.second,n);
                    std::pair<int,int> left{0,0};
                    for(int i=priority.first-1;i>=0;--i)if(!assembly.blockReady(i)){
                        int begin=i;while(begin>0&&i-begin+1<32&&!assembly.blockReady(begin-1))--begin;
                        left={begin,i+1};break;
                    }
                    const bool hasLeft=left.first<left.second,hasRight=right.first<right.second;
                    if(!hasLeft&&!hasRight)throw std::runtime_error("raster assembly progress lost");
                    const auto first=hasRight?right:left;
                    auto second=hasRight?left:std::make_pair(0,0);
                    if(hasRight&&!hasLeft)second=missing(right.second,n);
                    if(hasLeft&&!hasRight){
                        for(int i=left.first-1;i>=0;--i)if(!assembly.blockReady(i)){
                            int begin=i;while(begin>0&&i-begin+1<32&&!assembly.blockReady(begin-1))--begin;
                            second={begin,i+1};break;
                        }
                    }
                    if(second.first<second.second&&std::thread::hardware_concurrency()>=2){
                        std::future<RasterBatch> other;
                        try{other=std::async(std::launch::async,build,second);}catch(const std::system_error&){}
                        assembly.add(build(first));
                        if(other.valid()){assembly.add(other.get());assembly.countParallelBatch();}
                        else assembly.add(build(second));
                    }else assembly.add(build(first));
                }
                checkCancel();result.snapshot=prepareViewportTextures(assembly.finish(),position(),token.get());
            }
        }
        catch(const LayoutCancelled &){result.cancelled=true;}
        catch(const std::exception &e){result.error=QString::fromUtf8(e.what());}
        catch(...){result.error=QStringLiteral("unknown layout failure");}
        result.milliseconds=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        return result;
    });
}
void AsyncLayout::requestPriority(int anchor){
    if(priority_)priority_->anchor.store(anchor,std::memory_order_relaxed);
}
SnapshotPtr AsyncLayout::takeViewport(){
    if(!priority_)return {};
    std::lock_guard<std::mutex> lock(priority_->mutex);
    return std::move(priority_->viewport);
}
std::optional<LayoutResult> AsyncLayout::poll(){
    if(!job_.valid()||job_.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return std::nullopt;
    auto result=job_.get();cancel_.reset();priority_.reset();return result;
}
}
