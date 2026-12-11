#include "surface.hpp"
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGSimpleRectNode>
#include <QSGTransformNode>
#include <QSGTexture>
#include <QMatrix4x4>
#include <map>
#include <algorithm>

namespace prompter {
namespace {
struct Root:QSGNode{
    quint64 generation=0;
    const Snapshot *identity=nullptr;
    QSGTransformNode *canvas=new QSGTransformNode;
    QSGTransformNode *track=new QSGTransformNode;
    QSGSimpleRectNode *lead=new QSGSimpleRectNode;
    std::map<int,QSGSimpleTextureNode*> images,marks;
    Root(){appendChildNode(canvas);canvas->appendChildNode(track);canvas->appendChildNode(lead);}
    void clear(){for(auto &entry:images){track->removeChildNode(entry.second);delete entry.second;}images.clear();for(auto &entry:marks){track->removeChildNode(entry.second);delete entry.second;}marks.clear();}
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
void Surface::setSnapshot(SnapshotPtr s){snapshot_=std::move(s);update();}
void Surface::setPosition(double v){if(position_!=v){position_=v;update();}}
void Surface::setOptions(bool e,bool l,bool x,bool y){enter_=e;lead_=l;flipX_=x;flipY_=y;update();}
void Surface::geometryChange(const QRectF &now,const QRectF &before){QQuickItem::geometryChange(now,before);update();}
QSGNode *Surface::updatePaintNode(QSGNode *old,UpdatePaintNodeData*){
    auto *root=static_cast<Root*>(old);if(!root)root=new Root;
    if(!snapshot_||!window())return root;
    const auto &s=*snapshot_;
    if(root->generation!=s.generation||root->identity!=&s){root->clear();root->generation=s.generation;root->identity=&s;}
    const double scale=std::min(width()/s.width,height()/s.height);
    QMatrix4x4 canvas;canvas.translate((width()-s.width*scale)/2,(height()-s.height*scale)/2);
    canvas.scale(scale);if(flipX_){canvas.translate(s.width,0);canvas.scale(-1,1);}if(flipY_){canvas.translate(0,s.height);canvas.scale(1,-1);}root->canvas->setMatrix(canvas);
    const double shift=s.height/2.0-position_;
    QMatrix4x4 track;track.translate(0,shift);root->track->setMatrix(track);
    root->lead->setColor(lead_?QColor("#d94841"):QColor(Qt::transparent));
    root->lead->setRect(QRectF(0,s.height/2.0,s.width,1.5));
    // Binary-search only visible rows plus prefetch margin.
    const auto range=s.visibleRange(-shift-150,s.height-shift+150);
    const int lo=range.first,hi=range.second;
    discardOutside(root->images,root->track,lo,hi);
    discardOutside(root->marks,root->track,enter_?lo:0,enter_?hi:0);
    for(int i=lo;i<hi;++i){const auto &r=s.rows[i];
        if(!r.raster.isEmpty()&&!root->images.count(i)){auto image=r.image(s.width);if(!image.isNull()){auto *n=makeTexture(window(),root->track,image,QRectF(0,r.y,image.width(),image.height()));if(n)root->images.emplace(i,n);}}
        if(enter_&&r.enter&&!root->marks.count(i)){auto *n=makeTexture(window(),root->track,s.enterImage,QRectF(r.enterX,r.y,24,24));if(n)root->marks.emplace(i,n);}
    }
    renderedRows_.store(int(root->images.size()),std::memory_order_release);
    renderedMarks_.store(int(root->marks.size()),std::memory_order_release);
    renderedGeneration_.store(s.generation,std::memory_order_release);
    renderSerial_.fetch_add(1,std::memory_order_release);
    return root;
}
}
