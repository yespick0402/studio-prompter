#pragma once
#include "layout.hpp"
#include "frame_meter.hpp"
#include <QQuickItem>
#include <functional>
#include <QMouseEvent>
#include <QWheelEvent>

namespace prompter {
class Surface final : public QQuickItem {
public:
    explicit Surface(QQuickItem *parent=nullptr);
    void setSnapshot(SnapshotPtr value);
    void setSharpViewport(SharpViewportPtr value){if(sharp_!=value){sharp_=std::move(value);update();}}
    int sharpScale()const{return sharpScale_.load(std::memory_order_acquire);}
    int sharpRows()const{return sharpRows_.load(std::memory_order_acquire);}
    bool hidesMarkers()const{return hideMarkers_;}

    void setFrameMeter(std::shared_ptr<FrameMeter> meter){frameMeter_=std::move(meter);}
    void setPosition(double value);
    void setHideMarkers(bool hide){if(hideMarkers_!=hide){hideMarkers_=hide;update();}}
    void setOptions(bool enter,bool lead,bool flipX=false,bool flipY=false);
    void setBackground(const QColor &color);
    // Paint-only properties. Coordinates always come from the displayed snapshot.
    void setLeadAppearance(const std::optional<output::Geometry> &geometry);
    void setNavigation(std::function<void(double)> move,std::function<bool()> allowed);
    QRectF canvasRect() const;
    quint64 renderedGeneration() const {return renderedGeneration_.load(std::memory_order_acquire);}
    quint64 renderSerial() const {return renderSerial_.load(std::memory_order_acquire);}
    quint64 renderedDocumentEpoch() const {return renderedDocumentEpoch_.load(std::memory_order_acquire);}
    int renderedRows() const {return renderedRows_.load(std::memory_order_acquire);}
    int renderedMarks() const {return renderedMarks_.load(std::memory_order_acquire);}
    int renderedCues() const {return renderedCues_.load(std::memory_order_acquire);}
    int reusedTextures() const {return reusedTextures_.load(std::memory_order_acquire);}
    quint64 preparedUploads() const {return preparedUploads_.load(std::memory_order_acquire);}
    quint64 fallbackUploads() const {return fallbackUploads_.load(std::memory_order_acquire);}
protected:
    QSGNode *updatePaintNode(QSGNode *old,UpdatePaintNodeData *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseUngrabEvent() override {dragging_=false;}
    void wheelEvent(QWheelEvent *e) override;
    void geometryChange(const QRectF &now,const QRectF &before) override;
private:
    std::atomic<quint64> renderedGeneration_{0},renderSerial_{0},preparedUploads_{0},fallbackUploads_{0};
    std::atomic<int> renderedRows_{0},renderedMarks_{0},renderedCues_{0},reusedTextures_{0};
    std::function<void(double)> navigate_;std::function<bool()> allowed_;bool dragging_=false;double lastY_=0;
    // GUI writes, scene synchronization reads. A null submission must
    // invalidate old scene identity even when Qt coalesces two updates.
    quint64 documentEpoch_=0;
    std::atomic<quint64> renderedDocumentEpoch_{0};
    SnapshotPtr snapshot_;
    SharpViewportPtr sharp_;
    std::atomic<int> sharpScale_{1},sharpRows_{0};
    std::shared_ptr<FrameMeter> frameMeter_;
    double position_=0;
    bool enter_=false,lead_=true,flipX_=false,flipY_=false,hideMarkers_=false;
    QColor background_=Qt::black;
    struct LeadAppearance { QColor color; double thickness=1.5; bool visible=true; };
    std::optional<LeadAppearance> leadAppearance_;
};
}
