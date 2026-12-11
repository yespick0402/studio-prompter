#include "async_layout.hpp"
namespace prompter {
void AsyncLayout::start(LayoutInput input,quint64 generation,SnapshotPtr previous){
    if(busy())throw std::logic_error("layout worker already active");
    cancel_=std::make_shared<std::atomic_bool>(false);
    job_=std::async(std::launch::async,[input=std::move(input),generation,previous=std::move(previous),token=cancel_]() mutable {
        using Clock=std::chrono::steady_clock;
        const auto start=Clock::now();
        LayoutResult result;result.generation=generation;
        try{result.snapshot=buildLayout(std::move(input),generation,960,540,60,std::move(previous),token.get());}
        catch(const LayoutCancelled &){result.cancelled=true;}
        catch(const std::exception &e){result.error=QString::fromUtf8(e.what());}
        catch(...){result.error=QStringLiteral("unknown layout failure");}
        result.milliseconds=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        return result;
    });
}
std::optional<LayoutResult> AsyncLayout::poll(){
    if(!job_.valid()||job_.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return std::nullopt;
    auto result=job_.get();cancel_.reset();return result;
}
}
