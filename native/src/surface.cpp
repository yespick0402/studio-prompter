#include "surface.hpp"
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGSimpleRectNode>
#include <QSGTransformNode>
#include <QSGClipNode>
#include <QSGGeometry>
#include <QSGTexture>
#include <QMatrix4x4>
#include <QPainter>
#include <QFontMetrics>
#include <map>
#include <algorithm>

namespace prompter {
namespace {
struct Root:QSGNode{
    quint64 generation=0,documentEpoch=0;
    SnapshotPtr identity;
    int reused=0;bool hidden=false;
    SharpViewportPtr sharp;
    std::map<int,const PreparedRow*> sharpIdentity;
    QSGTransformNode *canvas=new QSGTransformNode;
    QSGClipNode *clip=new QSGClipNode;
    QSGSimpleRectNode *background=new QSGSimpleRectNode;
    QSGClipNode *textClip=new QSGClipNode;
    QSGTransformNode *track=new QSGTransformNode;
    QSGSimpleRectNode *lead=new QSGSimpleRectNode;
    std::map<int,QSGSimpleTextureNode*> images,marks,cues;
    QSGClipNode *cueClip=nullptr;
    QSGTransformNode *cueTrack=nullptr;
    static void initClip(QSGClipNode *node){
        node->setIsRectangular(true);auto *geometry=new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(),4);
        geometry->setDrawingMode(QSGGeometry::DrawTriangleStrip);node->setGeometry(geometry);node->setFlag(QSGNode::OwnsGeometry,true);
    }
    static void setClipBounds(QSGClipNode *node,const QRectF &bounds){
        if(node->clipRect()!=bounds){QSGGeometry::updateRectGeometry(node->geometry(),bounds);node->setClipRect(bounds);node->markDirty(QSGNode::DirtyGeometry);}
    }
    Root(){
        appendChildNode(canvas);canvas->appendChildNode(clip);initClip(clip);initClip(textClip);
        clip->appendChildNode(background);clip->appendChildNode(textClip);textClip->appendChildNode(track);
        // Lead alone is drawn in item coordinates, after the transformed
        // canvas. Text/marker clip, transforms and texture order are unchanged.
        appendChildNode(lead);
        background->setColor(Qt::black);
    }
    void updateSnapshot(const SnapshotPtr &next,bool hide){
        reused=0;
        // Textures belong to this window. Reuse only exact same-index pixel
        // bytes and dimensions; differing or shifted rows take normal upload.
        // Snapshot references keep previous bytes valid during comparison.
        for(auto it=images.begin();it!=images.end();){
            const int i=it->first;
            const bool same=identity&&identity->width==next->width&&i<identity->rows.size()&&i<next->rows.size()
                &&identity->rows[i].rasterHeight==next->rows[i].rasterHeight
                &&!next->rows[i].paintBytes(hide).isEmpty()&&identity->rows[i].paintBytes(hidden)==next->rows[i].paintBytes(hide);
            if(same&&sharpIdentity.count(i)==0){
                const auto &r=next->rows[i];auto rect=it->second->rect();rect.translate(0,r.y-identity->rows[i].y);it->second->setRect(rect);++reused;++it;
            }else{track->removeChildNode(it->second);delete it->second;it=images.erase(it);}
        }
        sharpIdentity.clear();sharp.reset();
        for(auto &entry:marks){track->removeChildNode(entry.second);delete entry.second;}marks.clear();
        for(auto &entry:cues){cueTrack->removeChildNode(entry.second);delete entry.second;}cues.clear();
        generation=next->generation;identity=next;hidden=hide;
    }
};
QSGSimpleTextureNode *makeTexture(QQuickWindow *window,QSGNode *parent,const QImage &image,const QRectF &rect){
    auto *texture=window->createTextureFromImage(image);
    if(!texture)return nullptr;
    auto *n=new QSGSimpleTextureNode;n->setTexture(texture);n->setOwnsTexture(true);n->setFiltering(QSGTexture::Linear);n->setRect(rect);parent->appendChildNode(n);return n;
}
template<typename Map>void discardOutside(Map &map,QSGNode *parent,int lo,int hi){
    for(auto it=map.begin();it!=map.end();){if(it->first<lo||it->first>=hi){parent->removeChildNode(it->second);delete it->second;it=map.erase(it);}else ++it;}
}
}
Surface::Surface(QQuickItem *p):QQuickItem(p){setFlag(ItemHasContents,true);setClip(true);}
void Surface::setNavigation(std::function<void(double)> move,std::function<bool()> allowed){navigate_=std::move(move);allowed_=std::move(allowed);setAcceptedMouseButtons(Qt::LeftButton);}
QRectF Surface::canvasRect() const{
    if(!snapshot_)return {};
    const double scale=std::min(width()/snapshot_->width,height()/snapshot_->height);
    return QRectF((width()-snapshot_->width*scale)/2,(height()-snapshot_->height*scale)/2,snapshot_->width*scale,snapshot_->height*scale);
}
void Surface::mousePressEvent(QMouseEvent *e){
    if(navigate_&&allowed_&&allowed_()&&canvasRect().contains(e->position())){dragging_=true;lastY_=e->position().y();e->accept();}else e->ignore();
}
void Surface::mouseMoveEvent(QMouseEvent *e){
    if(!dragging_||!allowed_||!allowed_()){dragging_=false;e->ignore();return;}
    const double scale=snapshot_?canvasRect().height()/snapshot_->height:0;
    if(scale>0)navigate_((lastY_-e->position().y())/scale);
    lastY_=e->position().y();e->accept();
}
void Surface::mouseReleaseEvent(QMouseEvent *e){dragging_=false;e->accept();}
void Surface::wheelEvent(QWheelEvent *e){
    if(!navigate_||!allowed_||!allowed_()||!canvasRect().contains(e->position())){e->accept();return;}
    const double scale=snapshot_?canvasRect().height()/snapshot_->height:0;
    if(scale>0){const double delta=e->pixelDelta().isNull()?-e->angleDelta().y()/120.0*80:-e->pixelDelta().y()/scale;navigate_(delta);}
    e->accept();
}
void Surface::setSnapshot(SnapshotPtr s){if(!s)++documentEpoch_;snapshot_=std::move(s);update();}
void Surface::setPosition(double v){if(position_!=v){position_=v;update();}}
void Surface::setOptions(bool e,bool l,bool x,bool y){enter_=e;lead_=l;flipX_=x;flipY_=y;update();}
void Surface::setBackground(const QColor &color){if(background_!=color){background_=color;update();}}
void Surface::setLeadAppearance(const std::optional<output::Geometry> &geometry){
    if(!geometry){
        if(leadAppearance_){leadAppearance_.reset();update();}
        return;
    }
    if(!geometry->valid())return;
    QColor color(geometry->leadColor);color.setAlphaF(geometry->leadOpacity/100.0);
    const LeadAppearance next{color,geometry->leadThicknessHalfPx/2.0,geometry->leadVisible};
    if(!leadAppearance_||leadAppearance_->color!=next.color||leadAppearance_->thickness!=next.thickness||leadAppearance_->visible!=next.visible){
        leadAppearance_=next;update();
    }
}
void Surface::geometryChange(const QRectF &now,const QRectF &before){QQuickItem::geometryChange(now,before);update();}
QSGNode *Surface::updatePaintNode(QSGNode *old,UpdatePaintNodeData*){
    auto *root=static_cast<Root*>(old);
    if(root&&root->documentEpoch!=documentEpoch_){delete root;root=nullptr;}
    if(!root){root=new Root;root->documentEpoch=documentEpoch_;}
    if(!snapshot_){
        // Explicit document replacement is different from a temporarily
        // incomplete viewport: discard the old document's scene graph.
        delete root;
        renderedRows_.store(0,std::memory_order_release);
        renderedMarks_.store(0,std::memory_order_release);
        renderedCues_.store(0,std::memory_order_release);
        renderedGeneration_.store(0,std::memory_order_release);
        renderedDocumentEpoch_.store(documentEpoch_,std::memory_order_release);
        sharpScale_.store(1,std::memory_order_release);sharpRows_.store(0,std::memory_order_release);
        if(frameMeter_)frameMeter_->scene(0);
        return nullptr;
    }
    if(!window())return root;
    const auto &s=*snapshot_;
    // Defense in depth: do not replace a coherent scene graph with an
    // incomplete viewport even if the controller submits a bad position.
    if(!s.viewportReady(position_))return root;
    if(root->generation!=s.generation||root->identity.get()!=&s||root->hidden!=hideMarkers_)root->updateSnapshot(snapshot_,hideMarkers_);
    const double scale=std::min(width()/s.width,height()/s.height);
    QMatrix4x4 canvas;canvas.translate((width()-s.width*scale)/2,(height()-s.height*scale)/2);
    canvas.scale(scale);if(flipX_){canvas.translate(s.width,0);canvas.scale(-1,1);}if(flipY_){canvas.translate(0,s.height);canvas.scale(1,-1);}root->canvas->setMatrix(canvas);
    const QRectF bounds(0,0,s.width,s.height);
    Root::setClipBounds(root->clip,bounds);
    // Keep historical unconfigured geometry exactly as before. Configured
    // geometry clips text and Enter markers, not background or lead.
    const QRectF safe=s.input.outputGeometry?
        QRectF(s.margin,s.clipTop(),s.width-s.margin-s.marginRight,s.clipBottom()-s.clipTop()):bounds;
    Root::setClipBounds(root->textClip,safe);
    root->background->setRect(bounds);root->background->setColor(background_);
    const double shift=s.shiftAt(position_);
    QMatrix4x4 track;track.translate(0,shift);root->track->setMatrix(track);
    LeadAppearance appearance{QColor("#d94841"),1.5,true};
    if(s.input.outputGeometry){
        const auto &g=*s.input.outputGeometry;
        appearance.color=QColor(g.leadColor);appearance.color.setAlphaF(g.leadOpacity/100.0);
        appearance.thickness=g.leadThicknessHalfPx/2.0;appearance.visible=g.leadVisible;
    }
    if(leadAppearance_)appearance=*leadAppearance_;
    root->lead->setColor(lead_&&appearance.visible?appearance.color:QColor(Qt::transparent));
    // Align only the painted lead to the physical pixel grid. In
    // particular, a 0.83-pixel Mac preview line must not depend on
    // fractional QPainter coverage or previously composited pixels.
    root->lead->setRect(output::deviceAlignedLead(canvasRect(),s.height,s.leadY(),
        appearance.thickness,window()->devicePixelRatio(),flipY_));
    // Common viewport calculation used by worker, readiness and scene graph.
    const auto range=s.viewportRange(position_,150);
    const int lo=range.first,hi=range.second;
    discardOutside(root->images,root->track,lo,hi);
    const auto activeSharp=sharp_&&sharp_->source==snapshot_&&sharp_->hide==hideMarkers_?sharp_:SharpViewportPtr{};
    // A texture's density and source image are part of its identity. Drop
    // only rows changing quality; no stale high-res pixels on edits/toggles.
    for(auto it=root->sharpIdentity.begin();it!=root->sharpIdentity.end();){
        if(it->first<lo||it->first>=hi)it=root->sharpIdentity.erase(it);else ++it;
    }
    for(auto it=root->images.begin();it!=root->images.end();){
        const auto *wanted=activeSharp?activeSharp->find(it->first):nullptr;
        const auto found=root->sharpIdentity.find(it->first);
        const auto *oldImage=found==root->sharpIdentity.end()?nullptr:found->second;
        if(wanted!=oldImage){
            root->track->removeChildNode(it->second);delete it->second;
            root->sharpIdentity.erase(it->first);it=root->images.erase(it);
        }else ++it;
    }
    root->sharp=activeSharp; // keep pointer identities alive until next update

    discardOutside(root->marks,root->track,enter_?lo:0,enter_?hi:0);
    for(int i=lo;i<hi;++i){const auto &r=s.rows[i];
        if(!r.paintBytes(hideMarkers_).isEmpty()&&!root->images.count(i)){
            QPoint origin;QImage image;const auto *hd=activeSharp?activeSharp->find(i):nullptr;
            const auto *prepared=s.preparedTexture(i,hideMarkers_);
            int density=1;
            if(hd){image=hd->image;origin=hd->origin;density=activeSharp->scale;}
            else if(prepared){origin=prepared->origin;image=prepared->image;}
            else image=r.textureImage(s.width,origin,hideMarkers_);
            if(!image.isNull()){
                auto *n=makeTexture(window(),root->track,image,QRectF(double(origin.x())/density,r.y+double(origin.y())/density,double(image.width())/density,double(image.height())/density));
                if(n){root->images.emplace(i,n);if(hd)root->sharpIdentity.emplace(i,hd);
                    else (prepared?preparedUploads_:fallbackUploads_).fetch_add(1,std::memory_order_release);}
            }
        }
        if(enter_&&r.enter&&!root->marks.count(i)){auto *n=makeTexture(window(),root->track,s.enterImage,QRectF(r.enterX,r.y,24,24));if(n)root->marks.emplace(i,n);}
    }
    // Optional number labels live in an existing horizontal gutter, never
    // in the body text track. Keep normal scene structure untouched when
    // no cues are visible. Clip to the same vertical safe area.
    if(s.input.zeroWidthMarkers&&!hideMarkers_){
        const bool left=s.margin>=s.marginRight;
        const int gutter=std::min(120,std::max(s.margin,s.marginRight)-4);
        if(gutter>=22){
            if(!root->cueTrack){
                root->cueClip=new QSGClipNode;Root::initClip(root->cueClip);
                root->cueTrack=new QSGTransformNode;root->clip->appendChildNode(root->cueClip);
                root->cueClip->appendChildNode(root->cueTrack);
            }
            Root::setClipBounds(root->cueClip,QRectF(0,s.clipTop(),s.width,s.clipBottom()-s.clipTop()));
            root->cueTrack->setMatrix(track);
            discardOutside(root->cues,root->cueTrack,lo,hi);
            for(int i=lo;i<hi;++i){
                const auto &r=s.rows[i];if(r.markerLabels.isEmpty()||root->cues.count(i))continue;
                const int h=std::min(24,int(std::floor(r.height)));
                if(h<8)continue;
                QImage image(gutter*2,h*2,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);
                QPainter painter(&image);painter.scale(2,2);painter.setRenderHint(QPainter::TextAntialiasing);
                QFont font=s.input.font;font.setPixelSize(std::max(8,std::min(16,h-3)));font.setBold(true);painter.setFont(font);
                painter.fillRect(QRectF(0,0,gutter,h),QColor("#293a50"));painter.setPen(QColor("#c9e5ff"));
                const auto text=QFontMetrics(font).elidedText(r.markerLabels,Qt::ElideRight,gutter-4);
                painter.drawText(QRectF(2,0,gutter-4,h),Qt::AlignCenter,text);painter.end();
                const double x=left?s.margin-gutter-2:s.width-s.marginRight+2;
                auto *node=makeTexture(window(),root->cueTrack,image,QRectF(x,r.y,gutter,h));
                if(node)root->cues.emplace(i,node);
            }
        }
    }
    if(root->cueTrack&&(!s.input.zeroWidthMarkers||hideMarkers_||std::max(s.margin,s.marginRight)<26))
        discardOutside(root->cues,root->cueTrack,0,0);
    renderedCues_.store(int(root->cues.size()),std::memory_order_release);
    reusedTextures_.store(root->reused,std::memory_order_release);
    sharpScale_.store(activeSharp?activeSharp->scale:1,std::memory_order_release);
    sharpRows_.store(int(root->sharpIdentity.size()),std::memory_order_release);
    renderedRows_.store(int(root->images.size()),std::memory_order_release);
    renderedMarks_.store(int(root->marks.size()),std::memory_order_release);
    renderedDocumentEpoch_.store(documentEpoch_,std::memory_order_release);
    renderedGeneration_.store(s.generation,std::memory_order_release);
    renderSerial_.fetch_add(1,std::memory_order_release);
    if(frameMeter_)frameMeter_->scene(s.generation);
    return root;
}
}
