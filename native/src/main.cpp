#include "document.hpp"
#include "script_document.hpp"
#include "script_markers.hpp"
#include "script_file.hpp"
#include "script_recovery.hpp"
#include "preset_store.hpp"
#include "history_store.hpp"
#include <QTableWidget>
#include <QHeaderView>
#include <deque>
#include <QJsonArray>
#include "output_screen.hpp"
#include "output_power.hpp"
#ifdef Q_OS_MACOS
#include "output_fullscreen_mac.hpp"
#endif
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include "layout.hpp"
#include "marker_layout.hpp"
#include "playback.hpp"
#include "surface.hpp"
#include "async_layout.hpp"
#include "frame_meter.hpp"
#include "tick_timing.hpp"
#include <QApplication>
#include <QWidget>
#include <QTextEdit>
#include <QTextBlock>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QColorDialog>
#include <QMouseEvent>
#include <QLinearGradient>
#include <QCheckBox>
#include <QSlider>
#include <QProxyStyle>
#include <QStyleOptionSlider>
#include <QFontInfo>
#include <QFontMetrics>
#include <QSizePolicy>
#include <QStringList>
#include <QPixmap>
#include <QIcon>
#include <QSplitter>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsProxyWidget>
#include <QResizeEvent>
#include <QInputMethodEvent>
#include <QScopedValueRollback>
#include <QTabWidget>
#include <QListWidget>
#include <QStackedWidget>
#include <QButtonGroup>
#include <QStyleFactory>
#include <QPalette>
#include <QQuickWindow>
#include <QElapsedTimer>
#include <limits>
#include <QTimer>
#include <QKeyEvent>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QInputDialog>
#include <QListView>
#include <QAbstractListModel>
#include <QScreen>
#include <QCursor>
#include <QHash>
#include <QSet>
#include <QSignalBlocker>
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QProcess>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QScrollArea>
#include <QKeySequenceEdit>
#include <QSettings>
#include <QScrollBar>
#include <QWheelEvent>
#include <QKeySequence>
#include <QShortcut>
#include <array>
#include <QClipboard>
#include <QMimeData>
#include <QToolTip>
#include <QFile>
#include <QTextStream>
#include <QThread>
#include <thread>
#include <future>
#include <chrono>
#include <QEventLoop>
#include <QSGRendererInterface>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <memory>
#include <functional>
#include <vector>
using namespace prompter;

// Preserve current paragraph attributes across consecutive Enter presses.
class ScriptEdit final : public QTextEdit {
public:
    using QTextEdit::QTextEdit;
    std::function<void()> userScroll;
    PasteResult pasteClipboard(bool rich){
        const auto *mime=QApplication::clipboard()->mimeData();
        return applyPaste(mime,rich);
    }
    PasteResult applyPaste(const QMimeData *mime,bool rich){
        auto c=textCursor();
        const auto result=(!mime||isReadOnly())?PasteResult::Rejected:pasteScript(c,*mime,rich);
        if(result!=PasteResult::Rejected){setTextCursor(c);ensureCursorVisible();}
        if(result==PasteResult::Rejected)QToolTip::showText(mapToGlobal(QPoint(12,12)),QStringLiteral("붙여넣기 취소: 지원하는 텍스트가 없거나 문서 한도를 초과했습니다."),this);
        else if(result==PasteResult::PlainFallback)QToolTip::showText(mapToGlobal(QPoint(12,12)),QStringLiteral("지원하지 않는 서식이 있어 순수 텍스트로 붙여넣었습니다."),this);
        return result;
    }
protected:
    bool canInsertFromMimeData(const QMimeData *source)const override{return source&&source->hasText()&&!isReadOnly();}
    void insertFromMimeData(const QMimeData *source) override{applyPaste(source,false);}
    void keyPressEvent(QKeyEvent *e) override {
        const auto mods=e->modifiers() & ~Qt::KeypadModifier;
        if(!isReadOnly()&&(e->key()==Qt::Key_Return||e->key()==Qt::Key_Enter)&&mods==Qt::NoModifier){
            auto c=textCursor();c.beginEditBlock();
            if(c.hasSelection())c.removeSelectedText();
            auto block=c.blockFormat();auto ch=c.charFormat();
            c.insertBlock(block,ch);c.endEditBlock();setTextCursor(c);ensureCursorVisible();e->accept();return;
        }
        QTextEdit::keyPressEvent(e);
    }
    void wheelEvent(QWheelEvent *e) override {QTextEdit::wheelEvent(e);if(userScroll)userScroll();}
};
// A view-only scale of the existing native editor. The same QTextDocument,
// native undo stack and widget handle every edit. Never use QTextEdit::zoomIn,
// which changes document font properties and can affect the prompter engine.
class EditorZoomView final : public QGraphicsView {
public:
    explicit EditorZoomView(ScriptEdit *editor,QWidget *parent=nullptr):QGraphicsView(parent),editor_(editor){
        auto *s=new QGraphicsScene(this);setScene(s);
        setFrameShape(QFrame::NoFrame);setAlignment(Qt::AlignLeft|Qt::AlignTop);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setTransformationAnchor(QGraphicsView::NoAnchor);setResizeAnchor(QGraphicsView::NoAnchor);
        setDragMode(QGraphicsView::NoDrag);setFocusPolicy(Qt::StrongFocus);
        setBackgroundBrush(QColor("#202329"));
        setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
        proxy_=s->addWidget(editor_);proxy_->setCacheMode(QGraphicsItem::NoCache);
        proxy_->setPos(0,0);editor_->setMinimumSize(1,1);proxy_->setMinimumSize(1,1);
        fitEditor();
    }
    int percent()const{return percent_;}
    QGraphicsProxyWidget *proxy()const{return proxy_;}
    bool editingFocus()const{
        auto *f=QApplication::focusWidget();
        return f&&(f==this||f==viewport()||f==editor_||editor_->isAncestorOf(f));
    }
    void focusEditor(){
        setFocus(Qt::OtherFocusReason);proxy_->setFocus(Qt::OtherFocusReason);editor_->setFocus(Qt::OtherFocusReason);
    }
    void setPercent(int percent){
        percent=std::clamp(percent,50,200);
        if(percent_==percent)return;
        const QPoint center(editor_->viewport()->width()/2,editor_->viewport()->height()/2);
        const auto anchor=editor_->cursorForPosition(center);
        const int previousOffset=editor_->cursorRect(anchor).center().y()-center.y();
        const double oldScale=percent_/100.0;
        percent_=percent;fitEditor();
        // Preserve the visible text near the center, including if the user
        // is editing away from the reading line with playback-follow off.
        const int target=editor_->viewport()->height()/2+int(std::lround(previousOffset*oldScale/(percent_/100.0)));
        auto *bar=editor_->verticalScrollBar();
        const int delta=editor_->cursorRect(anchor).center().y()-target;
        bar->setValue(std::clamp(bar->value()+delta,bar->minimum(),bar->maximum()));
    }
protected:
    void resizeEvent(QResizeEvent *event)override{
        QGraphicsView::resizeEvent(event);fitEditor();
    }
private:
    void fitEditor(){
        if(!proxy_)return;
        const double scale=percent_/100.0;
        const int w=std::max(1,int(std::floor(viewport()->width()/scale)));
        const int h=std::max(1,int(std::floor(viewport()->height()/scale)));
        setTransform(QTransform::fromScale(scale,scale));
        proxy_->resize(w,h);
        // Do not let Graphics View add a second scrolling layer.
        setSceneRect(QRectF(0,0,w,h));
    }
    ScriptEdit *editor_=nullptr;QGraphicsProxyWidget *proxy_=nullptr;int percent_=100;
};
// Qt maps Command to ControlModifier on macOS; physical Control is MetaModifier.
static constexpr Qt::KeyboardModifier reverseModifier(){
#ifdef Q_OS_MACOS
    return Qt::MetaModifier;
#else
    return Qt::ControlModifier;
#endif
}
static QKeySequence normalizedShortcut(const QKeySequence &seq){
    if(seq.count()!=1)return seq;
    const auto k=seq[0];
    if(k.key()==Qt::Key_Left||k.key()==Qt::Key_Right||k.key()==Qt::Key_Up||k.key()==Qt::Key_Down)
        return QKeySequence(QKeyCombination(k.keyboardModifiers() & ~Qt::KeypadModifier,k.key()));
    return seq;
}
enum class OperatorAction {Play,Slower,Faster,Reverse,Start,Output,Fullscreen,Topmost,Slower2,Faster2,Count};
static constexpr size_t legacyOperatorCount=8;
static constexpr bool optionalOperator(size_t i){return i>=size_t(OperatorAction::Topmost);}
struct OperatorKeys {
    std::array<QKeySequence,size_t(OperatorAction::Count)> keys{QKeySequence(Qt::Key_Space),QKeySequence(Qt::Key_Left),QKeySequence(Qt::Key_Right),
        QKeySequence(QKeyCombination(reverseModifier(),Qt::Key_Left)),QKeySequence(Qt::Key_Backspace),
        QKeySequence(Qt::Key_F5),QKeySequence(Qt::Key_F11),QKeySequence(Qt::Key_F6),
        QKeySequence(Qt::SHIFT|Qt::Key_Left),QKeySequence(Qt::SHIFT|Qt::Key_Right)};
    std::array<int,2> speedSteps{2,5};
    bool matches(OperatorAction action,const QKeySequence &key)const{
        return !keys[size_t(action)].isEmpty()&&normalizedShortcut(keys[size_t(action)])==normalizedShortcut(key);
    }
    QString label(OperatorAction action)const{return keys[size_t(action)].toString(QKeySequence::NativeText);}
};
struct LineKeys {
    std::array<QKeySequence,4> keys{QKeySequence(Qt::SHIFT|Qt::Key_Up),QKeySequence(Qt::SHIFT|Qt::Key_Down),QKeySequence(Qt::SHIFT|Qt::ALT|Qt::Key_Up),QKeySequence(Qt::SHIFT|Qt::ALT|Qt::Key_Down)};
    std::array<int,2> counts{1,10};
    bool valid(const OperatorKeys &operatorKeys=OperatorKeys{})const{
        const auto &fixed=operatorKeys.keys;
        for(int i=0;i<4;++i){
            if(keys[i].count()!=1||keys[i].isEmpty()||keys[i][0].key()==Qt::Key_unknown)return false;
            for(int j=0;j<i;++j)if(normalizedShortcut(keys[i])==normalizedShortcut(keys[j]))return false;
            for(const auto &k:fixed)if(normalizedShortcut(keys[i])==k)return false;
            const auto key=keys[i][0];
            if((key.keyboardModifiers()&~Qt::KeypadModifier)==Qt::NoModifier&&
                ((key.key()>=Qt::Key_0&&key.key()<=Qt::Key_9)||key.key()==Qt::Key_Return||key.key()==Qt::Key_Enter||key.key()==Qt::Key_Escape))return false;
        }
        return counts[0]>=1&&counts[0]<=100&&counts[1]>=1&&counts[1]<=100;
    }
    int delta(const QKeySequence &k)const{for(int i=0;i<4;++i)if(normalizedShortcut(keys[i])==normalizedShortcut(k))return (i%2?1:-1)*counts[i/2];return 0;}
};
// Validate the complete operator table before changing any live setting.
static QString operatorKeyError(const OperatorKeys &ops,const LineKeys &lines){
    if(ops.speedSteps[0]<1||ops.speedSteps[0]>100||ops.speedSteps[1]<1||ops.speedSteps[1]>100)
        return QStringLiteral("속도 조절량은 1~100입니다.");
    if(lines.counts[0]<1||lines.counts[0]>100||lines.counts[1]<1||lines.counts[1]>100)
        return QStringLiteral("줄 이동 수는 1~100입니다.");
    QList<QKeySequence> seen;
    auto validate=[&](const QKeySequence &raw)->QString{
        if(raw.count()!=1||raw.isEmpty()||raw[0].key()==Qt::Key_unknown||raw[0].key()==0)
            return QStringLiteral("비어 있거나 인식할 수 없는 키입니다.");
        const auto k=normalizedShortcut(raw);const auto combo=k[0];
        const auto code=combo.key();const auto mods=combo.keyboardModifiers()&~Qt::KeypadModifier;
        if(code==Qt::Key_Shift||code==Qt::Key_Control||code==Qt::Key_Alt||code==Qt::Key_Meta||
           code==Qt::Key_AltGr||code==Qt::Key_Tab||code==Qt::Key_Backtab||
           (mods==Qt::NoModifier&&(code==Qt::Key_Escape||code==Qt::Key_Return||code==Qt::Key_Enter||(code>=Qt::Key_0&&code<=Qt::Key_9))))
            return QStringLiteral("마커·취소·포커스 이동에 예약된 키입니다.");
        if(seen.contains(k))return QStringLiteral("중복 단축키: %1").arg(k.toString(QKeySequence::NativeText));
        // These standard file/editor actions remain native in this stage.
        for(auto standard:{QKeySequence::New,QKeySequence::Open,QKeySequence::Save,QKeySequence::SaveAs,
                           QKeySequence::Find,QKeySequence::Undo,QKeySequence::Redo,QKeySequence::Cut,
                           QKeySequence::Copy,QKeySequence::Paste,QKeySequence::SelectAll}){
            for(const auto &reserved:QKeySequence::keyBindings(standard))
                if(normalizedShortcut(reserved)==k)return QStringLiteral("파일·편집 단축키와 충돌: %1").arg(k.toString(QKeySequence::NativeText));
        }
        seen.append(k);return {};
    };
    for(size_t i=0;i<ops.keys.size();++i){if(optionalOperator(i)&&ops.keys[i].isEmpty())continue;const auto error=validate(ops.keys[i]);if(!error.isEmpty())return error;}
    for(const auto &k:lines.keys){const auto error=validate(k);if(!error.isEmpty())return error;}
    return {};
}
// Keep the historical 14 slots as an exact prefix. The last four fields
// are the two optional second-step keys followed by the two speed increments.
static QStringList encodeOperatorKeys(const OperatorKeys &ops,const LineKeys &lines){
    QStringList values;
    const auto append=[&](size_t i){values.append(optionalOperator(i)&&ops.keys[i].isEmpty()?QStringLiteral("unassigned"):normalizedShortcut(ops.keys[i]).toString(QKeySequence::PortableText));};
    for(size_t i=0;i<legacyOperatorCount;++i)append(i);
    for(const auto &k:lines.keys)values.append(normalizedShortcut(k).toString(QKeySequence::PortableText));
    for(auto count:lines.counts)values.append(QString::number(count));
    for(size_t i=legacyOperatorCount;i<ops.keys.size();++i)append(i);
    for(auto step:ops.speedSteps)values.append(QString::number(step));
    return values;
}
// Migrate only absent optional bindings. Preserve every previously stored
// key, and add each default only when it does not conflict.
static bool fillLegacyOperatorDefaults(OperatorKeys &ops,const LineKeys &lines,bool newPin){
    const auto first=newPin?size_t(OperatorAction::Topmost):legacyOperatorCount;
    for(size_t i=first;i<ops.keys.size();++i)ops.keys[i]=QKeySequence();
    if(!operatorKeyError(ops,lines).isEmpty())return false;
    const OperatorKeys defaults;
    for(size_t i=first;i<ops.keys.size();++i){
        ops.keys[i]=defaults.keys[i];
        if(!operatorKeyError(ops,lines).isEmpty())ops.keys[i]=QKeySequence();
    }
    return true;
}
static bool decodeOperatorKeys(const QStringList &values,OperatorKeys &ops,LineKeys &lines){
    const bool prePin=values.size()==13,preSpeed=prePin||values.size()==14;
    if(!preSpeed&&values.size()!=18)return false;
    OperatorKeys o;LineKeys l;
    int i=0;
    auto read=[&](QKeySequence &key,bool optional=false){
        const auto raw=values[i++];
        if(optional&&raw==QStringLiteral("unassigned")){key=QKeySequence();return true;}
        key=normalizedShortcut(QKeySequence::fromString(raw,QKeySequence::PortableText));
        return !key.isEmpty()&&key.count()==1&&key.toString(QKeySequence::PortableText)==raw;
    };
    auto readInt=[&](int &count){bool ok=false;const auto raw=values[i++];count=raw.toInt(&ok);return ok&&QString::number(count)==raw;};
    for(size_t j=0;j<legacyOperatorCount;++j){
        if(prePin&&j==size_t(OperatorAction::Topmost))continue;
        if(!read(o.keys[j],optionalOperator(j)))return false;
    }
    for(auto &key:l.keys)if(!read(key))return false;
    for(auto &count:l.counts)if(!readInt(count))return false;
    if(preSpeed){if(!fillLegacyOperatorDefaults(o,l,prePin))return false;}
    else{
        for(size_t j=legacyOperatorCount;j<o.keys.size();++j)if(!read(o.keys[j],true))return false;
        for(auto &step:o.speedSteps)if(!readInt(step))return false;
    }
    if(!operatorKeyError(o,l).isEmpty())return false;
    ops=o;lines=l;return true;
}
static bool writeLocalKeyTable(QSettings &settings,const QString &name,const QStringList &values){
    if(!settings.isWritable()||settings.status()!=QSettings::NoError)return false;
    const bool had=settings.contains(name);const auto old=settings.value(name);
    settings.setValue(name,values);settings.sync();
    if(settings.status()==QSettings::NoError)return true;
    if(had)settings.setValue(name,old);else settings.remove(name);settings.sync();return false;
}
static bool writeOperatorKeys(QSettings &settings,const OperatorKeys &ops,const LineKeys &lines){
    if(!operatorKeyError(ops,lines).isEmpty())return false;
    return writeLocalKeyTable(settings,QStringLiteral("OperatorKeysV1/table"),encodeOperatorKeys(ops,lines));
}
enum class EditAction {New,Open,Save,SaveAs,Find,Undo,Redo,Cut,Copy,Paste,SelectAll,Bold,Italic,Underline,Strike,Count};
static constexpr std::array<QKeySequence::StandardKey,11> editStandards{
    QKeySequence::New,QKeySequence::Open,QKeySequence::Save,QKeySequence::SaveAs,QKeySequence::Find,
    QKeySequence::Undo,QKeySequence::Redo,QKeySequence::Cut,QKeySequence::Copy,QKeySequence::Paste,QKeySequence::SelectAll};
static constexpr size_t firstFormatAction=size_t(EditAction::Bold);
static const std::array<const char*,4> formatButtonNames{"bold","italic","underline","strike"};
static QKeySequence defaultEditKey(size_t i){
    if(i<editStandards.size())return QKeySequence(editStandards[i]);
    // Qt ControlModifier is Command on macOS, Ctrl on Windows.
    switch(EditAction(i)){
    case EditAction::Bold:return QKeySequence(Qt::CTRL|Qt::Key_B);
    case EditAction::Italic:return QKeySequence(Qt::CTRL|Qt::Key_I);
    case EditAction::Underline:return QKeySequence(Qt::CTRL|Qt::Key_U);
    case EditAction::Strike:return QKeySequence(Qt::CTRL|Qt::SHIFT|Qt::Key_X);
    default:return {};
    }
}
struct EditKeys {
    std::array<QKeySequence,size_t(EditAction::Count)> keys;
    EditKeys(){for(size_t i=0;i<keys.size();++i)keys[i]=defaultEditKey(i);}
    bool changed(size_t i)const{return keys[i]!=defaultEditKey(i);}
    QString label(EditAction a)const{return keys[size_t(a)].toString(QKeySequence::NativeText);}
};
static QString allKeyError(const OperatorKeys &ops,const LineKeys &lines,const EditKeys &edit){
    const auto opError=operatorKeyError(ops,lines);if(!opError.isEmpty())return opError;
    QList<QKeySequence> seen;
    for(const auto &k:ops.keys)if(!k.isEmpty())seen.append(normalizedShortcut(k));
    for(const auto &k:lines.keys)seen.append(normalizedShortcut(k));
    for(size_t i=0;i<edit.keys.size();++i){
        const auto &raw=edit.keys[i];
        if(i>=firstFormatAction&&raw.isEmpty())continue;
        if(raw.isEmpty()||raw.count()!=1)return QStringLiteral("파일·편집 키는 한 번에 누르는 키 하나를 지정하세요.");
        const auto k=normalizedShortcut(raw);const auto code=k[0].key();const auto mods=k[0].keyboardModifiers()&~Qt::KeypadModifier;
        const bool function=code>=Qt::Key_F1&&code<=Qt::Key_F35;
        // Never capture ordinary typing, navigation, Enter, IME or focus keys.
        // Shift alone with a printable key and Ctrl+Alt (AltGr) are unsafe.
        const bool command=mods.testFlag(Qt::ControlModifier)||mods.testFlag(Qt::MetaModifier);
        if(code==Qt::Key_unknown||code==0||code==Qt::Key_Escape||code==Qt::Key_Tab||code==Qt::Key_Backtab||
           code==Qt::Key_Return||code==Qt::Key_Enter||code==Qt::Key_Shift||code==Qt::Key_Control||
           code==Qt::Key_Meta||code==Qt::Key_Alt||code==Qt::Key_AltGr||
           (!function&&!command)||(mods.testFlag(Qt::ControlModifier)&&mods.testFlag(Qt::AltModifier)))
            return QStringLiteral("파일·편집 키는 입력을 보호하는 Ctrl/Cmd 조합 또는 기능키를 사용하세요.");
        if(seen.contains(k))return QStringLiteral("중복 단축키: %1").arg(k.toString(QKeySequence::NativeText));
        // Keep platform-native alternate editing bindings reserved even when
        // remapped. This avoids stealing another action's native aliases.
        for(size_t j=0;j<editStandards.size();++j)if(j!=i)
            for(const auto &reserved:QKeySequence::keyBindings(editStandards[j]))
                if(normalizedShortcut(reserved)==k)return QStringLiteral("다른 표준 편집 키와 충돌: %1").arg(k.toString(QKeySequence::NativeText));
        seen.append(k);
    }
    return {};
}
static QStringList encodeEditKeys(const EditKeys &edit){
    QStringList out;for(size_t i=0;i<edit.keys.size();++i)out.append(i>=firstFormatAction&&edit.keys[i].isEmpty()?QStringLiteral("unassigned"):normalizedShortcut(edit.keys[i]).toString(QKeySequence::PortableText));return out;
}
static bool decodeEditKeys(const QStringList &values,const OperatorKeys &ops,const LineKeys &lines,EditKeys &edit){
    const bool legacy=values.size()==int(firstFormatAction);
    if(!legacy&&values.size()!=int(EditAction::Count))return false;
    EditKeys candidate;
    for(size_t i=0;i<candidate.keys.size();++i){
        if(i>=firstFormatAction&&(legacy||values[int(i)]==QStringLiteral("unassigned"))){candidate.keys[i]=QKeySequence();continue;}
        const auto raw=values[int(i)];auto k=normalizedShortcut(QKeySequence::fromString(raw,QKeySequence::PortableText));
        if(k.isEmpty()||k.count()!=1||k.toString(QKeySequence::PortableText)!=raw)return false;
        candidate.keys[i]=k;
    }
    if(!allKeyError(ops,lines,candidate).isEmpty())return false;
    if(legacy){
        for(size_t i=firstFormatAction;i<candidate.keys.size();++i){
            candidate.keys[i]=defaultEditKey(i);
            if(!allKeyError(ops,lines,candidate).isEmpty())candidate.keys[i]=QKeySequence();
        }
    }
    edit=candidate;return true;
}
// Old tables never contained the new pin binding. Preserve existing edit
// shortcuts if the newly supplied default alone conflicts. Explicit new
// tables must still reject conflicts, not silently change a saved binding.
static bool decodeEditKeysWithPinMigration(const QStringList &values,OperatorKeys &ops,const LineKeys &lines,EditKeys &edit,bool legacy){
    if(decodeEditKeys(values,ops,lines,edit))return true;
    if(!legacy)return false;
    auto migrated=ops;migrated.keys[size_t(OperatorAction::Topmost)]=QKeySequence();
    if(!decodeEditKeys(values,migrated,lines,edit))return false;
    ops=migrated;return true;
}
static bool writeEditKeys(QSettings &settings,const OperatorKeys &ops,const LineKeys &lines,const EditKeys &edit){
    if(!allKeyError(ops,lines,edit).isEmpty())return false;
    return writeLocalKeyTable(settings,QStringLiteral("EditKeysV1/table"),encodeEditKeys(edit));
}
// Absolute seek on track clicks; keep the native slider handle/drag behavior.
class TimelineStyle final : public QProxyStyle {
public:
    int styleHint(QStyle::StyleHint hint,const QStyleOption *option=nullptr,const QWidget *widget=nullptr,QStyleHintReturn *data=nullptr) const override {
        if(hint==QStyle::SH_Slider_AbsoluteSetButtons)return int(Qt::LeftButton);
        if(hint==QStyle::SH_Slider_PageSetButtons)return int(Qt::NoButton);
        return QProxyStyle::styleHint(hint,option,widget,data);
    }
};
struct ToolbarFormat {
    QFont font;
    QColor foreground,background;
    double spacing=0,row=DefaultRowFactor;
    int size=45;
    bool bold=false,italic=false,underline=false,strike=false;
};
static ToolbarFormat toolbarFormat(const QTextDocument &doc,const QTextCharFormat &format,double row){
    ToolbarFormat f;f.font=format.font().resolve(doc.defaultFont());
    f.size=f.font.pixelSize()>0?f.font.pixelSize():QFontInfo(f.font).pixelSize();
    f.spacing=f.font.letterSpacingType()==QFont::AbsoluteSpacing?f.font.letterSpacing():0;
    f.row=row;f.bold=f.font.weight()>=QFont::Bold;f.italic=f.font.italic();f.underline=f.font.underline();f.strike=f.font.strikeOut();
    f.foreground=format.foreground().style()==Qt::NoBrush?QColor(Qt::white):format.foreground().color();
    if(format.background().style()!=Qt::NoBrush&&format.background().color().alpha()>0)f.background=format.background().color();
    return f;
}
// Typed comparisons avoid allocating strings for every fragment of long selections.
using MixedFields=std::array<bool,10>;
static void compareFormats(MixedFields &mixed,const ToolbarFormat &a,const ToolbarFormat &b){
    mixed[0]|=a.font.family()!=b.font.family();
    mixed[1]|=a.size!=b.size;
    mixed[2]|=std::abs(a.spacing-b.spacing)>1e-9;
    mixed[3]|=std::abs(a.row-b.row)>1e-9;
    mixed[4]|=a.bold!=b.bold;
    mixed[5]|=a.italic!=b.italic;
    mixed[6]|=a.underline!=b.underline;
    mixed[7]|=a.strike!=b.strike;
    mixed[8]|=a.foreground!=b.foreground;
    mixed[9]|=a.background!=b.background;
}
static QStringList mixedFieldNames(const MixedFields &mixed){
    const std::array<QString,10> names{QStringLiteral("글꼴"),QStringLiteral("글자 크기"),QStringLiteral("자간"),QStringLiteral("행간"),
        QStringLiteral("굵기"),QStringLiteral("기울임"),QStringLiteral("밑줄"),QStringLiteral("취소선"),QStringLiteral("글자색"),QStringLiteral("글자 음영")};
    QStringList result;
    for(size_t i=0;i<mixed.size();++i)if(mixed[i])result.append(names[i]);
    return result;
}
class BackgroundUndo final : public QAbstractUndoItem {
public:
    BackgroundUndo(std::function<void(QColor)> apply,QColor before,QColor after)
        : apply_(std::move(apply)),before_(before),after_(after){}
    void undo() override{apply_(before_);}
    void redo() override{apply_(after_);}
private:
    std::function<void(QColor)> apply_;QColor before_,after_;
};
class GeometryUndo final : public QAbstractUndoItem {
public:
    using Value=std::optional<output::Geometry>;
    GeometryUndo(std::function<void(Value)> apply,Value before,Value after)
        : apply_(std::move(apply)),before_(std::move(before)),after_(std::move(after)){}
    void undo() override{apply_(before_);}
    void redo() override{apply_(after_);}
private:
    std::function<void(Value)> apply_;Value before_,after_;
};
// Portable output controls. The owner supplies one atomic, validated commit.
// No file, screen identity, renderer or history ownership in this widget.
class GeometryControls final : public QWidget {
public:
    using Commit=std::function<bool(const output::Geometry&)>;
    using MonitorRatio=std::function<std::optional<QSize>()>;
    GeometryControls(const output::Geometry &initial,Commit commit,MonitorRatio monitor,QWidget *parent=nullptr)
        : QWidget(parent),current_(initial),commit_(std::move(commit)),monitor_(std::move(monitor)){
        auto *root=new QVBoxLayout(this);
        auto *forms=new QHBoxLayout;root->addLayout(forms);
        auto *left=new QFormLayout;auto *right=new QFormLayout;
        forms->addLayout(left,1);forms->addLayout(right,1);
        ratio_=new QComboBox;ratio_->setObjectName("geometryRatio");
        const std::array<std::pair<const char *,int>,6> presets{{{"16:9",540},{"16:10",600},{"4:3",720},{"5:4",768},{"21:9",411},{"9:16",1707}}};
        for(const auto &p:presets)ratio_->addItem(QString::fromLatin1(p.first),p.second);
        ratio_->addItem(QStringLiteral("사용자 지정"),0);
        int index=ratio_->findData(initial.canvasHeight);
        ratio_->setCurrentIndex(index>=0?index:ratio_->count()-1);
        left->addRow(QStringLiteral("화면 비율"),ratio_);
        ratioW_=integer("geometryRatioWidth",1,8192,960);
        ratioH_=integer("geometryRatioHeight",1,8192,initial.canvasHeight);
        auto *pair=new QWidget;auto *pairLayout=new QHBoxLayout(pair);pairLayout->setContentsMargins(0,0,0,0);
        pairLayout->addWidget(ratioW_);pairLayout->addWidget(new QLabel(":"));pairLayout->addWidget(ratioH_);
        left->addRow(QStringLiteral("사용자 비율"),pair);
        auto *monitorButton=new QPushButton(QStringLiteral("선택한 모니터 비율 사용"));monitorButton->setObjectName("geometryMonitorRatio");
        left->addRow(monitorButton);
        effective_=new QLabel;effective_->setObjectName("geometryEffective");left->addRow(QStringLiteral("기준 해상도"),effective_);
        ml_=percent("geometryMarginLeft",4000,initial.marginLeft);mr_=percent("geometryMarginRight",4000,initial.marginRight);
        mt_=percent("geometryMarginTop",4000,initial.marginTop);mb_=percent("geometryMarginBottom",4000,initial.marginBottom);
        left->addRow(QStringLiteral("왼쪽 여백"),ml_);left->addRow(QStringLiteral("오른쪽 여백"),mr_);
        left->addRow(QStringLiteral("위 여백"),mt_);left->addRow(QStringLiteral("아래 여백"),mb_);
        visible_=new QCheckBox(QStringLiteral("리딩라인 표시"));visible_->setObjectName("geometryLeadVisible");visible_->setChecked(initial.leadVisible);
        right->addRow(visible_);
        pos_=percent("geometryLeadPosition",10000,initial.leadPosition);right->addRow(QStringLiteral("리딩라인 위치"),pos_);
        color_=new QLineEdit(initial.leadColor);color_->setObjectName("geometryLeadColor");color_->setMaxLength(9);
        auto *pick=new QPushButton(QStringLiteral("색상 선택"));pick->setObjectName("geometryPickColor");
        auto *colorRow=new QWidget;auto *colorLayout=new QHBoxLayout(colorRow);colorLayout->setContentsMargins(0,0,0,0);colorLayout->addWidget(color_);colorLayout->addWidget(pick);
        right->addRow(QStringLiteral("리딩라인 색상"),colorRow);
        opacity_=integer("geometryLeadOpacity",0,100,initial.leadOpacity);opacity_->setSuffix("%");
        right->addRow(QStringLiteral("불투명도"),opacity_);
        thickness_=new QDoubleSpinBox;thickness_->setObjectName("geometryLeadThickness");thickness_->setDecimals(1);thickness_->setRange(.5,25);thickness_->setSingleStep(.5);thickness_->setValue(initial.leadThicknessHalfPx/2.0);thickness_->setSuffix(" px");
        right->addRow(QStringLiteral("리딩라인 두께"),thickness_);
        start_=new QComboBox;start_->setObjectName("geometryStartMode");start_->addItem(QStringLiteral("리딩라인 따라가기"),"lead");start_->addItem(QStringLiteral("사용자 지정"),"custom");start_->setCurrentIndex(start_->findData(initial.startMode));
        startPos_=percent("geometryStartPosition",12000,initial.startPosition);
        right->addRow(QStringLiteral("재생 시작"),start_);right->addRow(QStringLiteral("시작 위치"),startPos_);
        end_=new QComboBox;end_->setObjectName("geometryEndMode");end_->addItem(QStringLiteral("마지막 줄이 리딩라인 통과"),"lead");end_->addItem(QStringLiteral("마지막 줄이 위 여백 통과"),"top");end_->setCurrentIndex(end_->findData(initial.endMode));
        right->addRow(QStringLiteral("재생 종료"),end_);
        status_=new QLabel;status_->setObjectName("geometryValidation");status_->setWordWrap(true);root->addWidget(status_);
        const std::pair<QWidget*,QString> labels[]={
            {ratio_,QStringLiteral("화면 비율")},{ratioW_,QStringLiteral("사용자 비율 가로")},{ratioH_,QStringLiteral("사용자 비율 세로")},
            {ml_,QStringLiteral("왼쪽 여백")},{mr_,QStringLiteral("오른쪽 여백")},{mt_,QStringLiteral("위 여백")},{mb_,QStringLiteral("아래 여백")},
            {pos_,QStringLiteral("리딩라인 위치")},{color_,QStringLiteral("리딩라인 색상 HEX")},{opacity_,QStringLiteral("리딩라인 불투명도")},
            {thickness_,QStringLiteral("리딩라인 두께")},{start_,QStringLiteral("재생 시작 방식")},{startPos_,QStringLiteral("재생 시작 위치")},
            {end_,QStringLiteral("재생 종료 방식")}
        };
        for(const auto &label:labels)label.first->setAccessibleName(label.second);
        auto *hint=new QLabel(QStringLiteral("유효한 설정만 즉시 반영됩니다. 위·아래 여백은 고정 텍스트 영역이며 리딩라인은 화면 전체를 기준으로 합니다."));
        hint->setWordWrap(true);root->addWidget(hint);root->addStretch();
        for(auto *s:{ml_,mr_,mt_,mb_,pos_,startPos_,thickness_})
            connect(s,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double){commitControls();});
        connect(opacity_,qOverload<int>(&QSpinBox::valueChanged),this,[this](int){commitControls();});
        connect(visible_,&QCheckBox::toggled,this,[this](bool){commitControls();});
        connect(color_,&QLineEdit::editingFinished,this,[this]{commitControls();});
        connect(ratio_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){
            if(ratio_->currentData().toInt()==0){
                const QSignalBlocker a(ratioW_),b(ratioH_);ratioW_->setValue(960);ratioH_->setValue(current_.canvasHeight);
            }
            updateEnabled();commitControls();
        });
        for(auto *s:{ratioW_,ratioH_})connect(s,&QSpinBox::editingFinished,this,[this]{commitControls();});
        connect(start_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){updateEnabled();commitControls();});
        connect(end_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){commitControls();});
        connect(pick,&QPushButton::clicked,this,[this]{
            auto color=QColorDialog::getColor(QColor(current_.leadColor),this,QStringLiteral("리딩라인 색상"));
            if(color.isValid()){color.setAlpha(255);color_->setText(color.name(QColor::HexArgb).toUpper());commitControls();}
        });
        connect(monitorButton,&QPushButton::clicked,this,[this]{
            const auto size=monitor_?monitor_():std::nullopt;
            if(!size||!output::Geometry::heightForRatio(size->width(),size->height())){error(QStringLiteral("선택한 모니터의 비율을 사용할 수 없습니다."));return;}
            const QSignalBlocker a(ratio_),b(ratioW_),c(ratioH_);
            ratio_->setCurrentIndex(ratio_->count()-1);ratioW_->setValue(size->width());ratioH_->setValue(size->height());
            updateEnabled();commitControls();
        });
        updateEnabled();showCurrent();
    }
private:
    static QSpinBox *integer(const char *name,int lo,int hi,int value){
        auto *s=new QSpinBox;s->setObjectName(QString::fromLatin1(name));s->setRange(lo,hi);s->setValue(value);return s;
    }
    static QDoubleSpinBox *percent(const char *name,int maximum,int value){
        auto *s=new QDoubleSpinBox;s->setObjectName(QString::fromLatin1(name));s->setDecimals(2);s->setRange(0,maximum/100.0);s->setSingleStep(.01);s->setValue(value/100.0);s->setSuffix("%");return s;
    }
    static int bp(QDoubleSpinBox *s){return int(std::lround(s->value()*100));}
    void updateEnabled(){
        const bool custom=ratio_->currentData().toInt()==0;ratioW_->setEnabled(custom);ratioH_->setEnabled(custom);
        startPos_->setEnabled(start_->currentData().toString()=="custom");
    }
    void error(const QString &message){status_->setText(message);status_->setStyleSheet("color:#f1a18b");}
    void showCurrent(){
        effective_->setText(QStringLiteral("960 × %1").arg(current_.canvasHeight));
        status_->setStyleSheet("");status_->setText(QStringLiteral("반영된 설정"));
    }
    void commitControls(){
        output::Geometry g=current_;const int preset=ratio_->currentData().toInt();
        const auto height=preset?std::optional<int>(preset):output::Geometry::heightForRatio(ratioW_->value(),ratioH_->value());
        if(!height){error(QStringLiteral("지원 가능한 화면 비율 범위를 벗어났습니다."));return;}
        g.canvasHeight=*height;g.marginLeft=bp(ml_);g.marginRight=bp(mr_);g.marginTop=bp(mt_);g.marginBottom=bp(mb_);
        g.leadVisible=visible_->isChecked();g.leadPosition=bp(pos_);g.leadColor=color_->text();
        if(g.leadColor.size()==7&&g.leadColor.startsWith('#'))g.leadColor="#FF"+g.leadColor.mid(1);
        g.leadOpacity=opacity_->value();g.leadThicknessHalfPx=int(std::lround(thickness_->value()*2));
        // Reject manually entered quarter-pixel values rather than rounding them.
        if(std::abs(thickness_->value()*2-g.leadThicknessHalfPx)>1e-7){error(QStringLiteral("두께는 0.5 px 단위로 입력하세요."));return;}
        g.startMode=start_->currentData().toString();g.startPosition=bp(startPos_);g.endMode=end_->currentData().toString();
        if(!g.valid()){error(QStringLiteral("잘못된 송출 설정입니다. 색상과 입력값을 확인하세요."));return;}
        if(g.json()!=current_.json()&&(!commit_||!commit_(g))){error(QStringLiteral("설정을 반영하지 못했습니다."));return;}
        current_=g;showCurrent();
    }
    output::Geometry current_;Commit commit_;MonitorRatio monitor_;
    QComboBox *ratio_=nullptr,*start_=nullptr,*end_=nullptr;
    QSpinBox *ratioW_=nullptr,*ratioH_=nullptr,*opacity_=nullptr;
    QDoubleSpinBox *ml_=nullptr,*mr_=nullptr,*mt_=nullptr,*mb_=nullptr,*pos_=nullptr,*startPos_=nullptr,*thickness_=nullptr;
    QCheckBox *visible_=nullptr;QLineEdit *color_=nullptr;QLabel *effective_=nullptr,*status_=nullptr;
};
// Virtual list: store source and index, not one widget/string per marker.
class MarkerListModel final : public QAbstractListModel {
public:
    MarkerListModel(QString source,markers::Index index,QObject *parent=nullptr)
        :QAbstractListModel(parent),source_(std::move(source)),index_(std::move(index)){}
    int rowCount(const QModelIndex &parent={})const override{return parent.isValid()?0:int(index_.entries().size());}
    QVariant data(const QModelIndex &row,int role=Qt::DisplayRole)const override{
        if(!row.isValid()||row.row()<0||row.row()>=rowCount())return {};
        const auto &m=index_.entries()[row.row()];
        if(role==Qt::UserRole)return m.offset;
        if(role!=Qt::DisplayRole&&role!=Qt::ToolTipRole)return {};
        const int begin=std::max(0,m.offset-28);
        const int end=std::min(int(source_.size()),m.offset+m.length+48);
        auto context=source_.mid(begin,std::min(120,end-begin));context.replace(u'\n',u' ');
        auto number=m.number.left(64);if(m.number.size()>64)number+=QStringLiteral("…");
        const int count=index_.count(m.number);
        return QStringLiteral("#%1 · 위치 %2%3 · %4").arg(number).arg(m.offset+1)
            .arg(count>1?QStringLiteral(" · 중복 %1개").arg(count):QString()).arg(context);
    }
    std::optional<markers::Marker> occurrence(const QModelIndex &row)const{
        if(row.model()!=this||row.row()<0||row.row()>=rowCount())return {};
        return index_.entries()[row.row()];
    }
private:
    QString source_;markers::Index index_;
};
// PHASE08-02A: local palette preferences, separate from portable document styles.
using FavoriteColors=std::array<QColor,10>;
static FavoriteColors defaultFavorites(){
    return {QColor("#FFFFFF"),QColor("#F3D34A"),QColor("#FF5656"),QColor("#6DA9F0"),QColor("#72E5B2"),QColor("#000000"),
        QColor("#F3D34A"),QColor("#326EB8"),QColor("#713A42"),QColor("#202329")};
}
static QColor pickerHex(const QString &text){
    if(text.size()!=7||!text.startsWith('#'))return {};
    for(int i=1;i<7;++i)if(!QStringLiteral("0123456789abcdefABCDEF").contains(text[i]))return {};
    return QColor(text);
}
static FavoriteColors readFavorites(QSettings &settings){
    auto result=defaultFavorites();const auto stored=settings.value("ColorFavoritesV1/rgb").toStringList();
    if(stored.size()!=int(result.size()))return result;
    for(size_t i=0;i<result.size();++i){const auto c=pickerHex(stored[int(i)]);if(!c.isValid())return defaultFavorites();result[i]=c;}
    return result;
}
static bool writeFavorites(QSettings &settings,const FavoriteColors &colors){
    if(!settings.isWritable()||settings.status()!=QSettings::NoError)return false;
    QStringList list;for(const auto &c:colors){if(!c.isValid()||c.alpha()!=255)return false;list<<c.name();}
    const auto key=QStringLiteral("ColorFavoritesV1/rgb");const bool had=settings.contains(key);const auto old=settings.value(key);
    settings.setValue(key,list);settings.sync();if(settings.status()==QSettings::NoError)return true;
    if(had)settings.setValue(key,old);else settings.remove(key);settings.sync();return false;
}
static void paletteSwatch(QPushButton *b,const QColor &c,const QString &name,bool fixedNone=false){
    QPixmap pix(18,18);pix.fill(fixedNone?QColor(Qt::white):c);
    QPainter p(&pix);p.setPen(QColor("#929cab"));p.drawRect(0,0,17,17);
    if(fixedNone){p.setPen(QPen(QColor("#e21e36"),2));p.drawLine(2,15,15,2);}p.end();
    b->setIcon(QIcon(pix));b->setIconSize(QSize(18,18));b->setText(QString());
    const auto desc=fixedNone?name:name+" "+c.name().toUpper();b->setAccessibleName(desc);b->setToolTip(desc);
    b->setFixedSize(26,28);b->setStyleSheet("padding:2px;");
}
class ColorField final : public QWidget {
public:
    explicit ColorField(QWidget *parent=nullptr):QWidget(parent){
        setMinimumSize(220,140);setFocusPolicy(Qt::StrongFocus);setAccessibleName(QStringLiteral("채도 및 명도 색상 영역 · 방향키로 조절"));
    }
    std::function<void(int,int)> changed;
    void setValues(int h,int s,int v){h_=h;s_=s;v_=v;update();}
protected:
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);const QRectF a=rect().adjusted(1,1,-2,-2);
        QLinearGradient horizontal(a.topLeft(),a.topRight());horizontal.setColorAt(0,Qt::white);horizontal.setColorAt(1,QColor::fromHsv(h_,255,255));p.fillRect(a,horizontal);
        QLinearGradient vertical(a.topLeft(),a.bottomLeft());vertical.setColorAt(0,QColor(0,0,0,0));vertical.setColorAt(1,Qt::black);p.fillRect(a,vertical);
        const QPointF pos(a.left()+a.width()*s_/255.0,a.top()+a.height()*(255-v_)/255.0);
        p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(Qt::black,3));p.drawEllipse(pos,5,5);p.setPen(QPen(Qt::white,1));p.drawEllipse(pos,5,5);
        if(hasFocus()){p.setPen(QColor("#83b8ec"));p.drawRect(rect().adjusted(0,0,-1,-1));}
    }
    void mousePressEvent(QMouseEvent *e)override{if(e->button()==Qt::LeftButton){setFocus();pick(e->position());e->accept();}}
    void mouseMoveEvent(QMouseEvent *e)override{if(e->buttons()&Qt::LeftButton){pick(e->position());e->accept();}}
    void keyPressEvent(QKeyEvent *e)override{
        int s=s_,v=v_;switch(e->key()){case Qt::Key_Left:s-=5;break;case Qt::Key_Right:s+=5;break;case Qt::Key_Up:v+=5;break;case Qt::Key_Down:v-=5;break;default:QWidget::keyPressEvent(e);return;}
        if(changed)changed(std::clamp(s,0,255),std::clamp(v,0,255));e->accept();
    }
private:
    void pick(QPointF pos){const auto a=rect().adjusted(1,1,-2,-2);const int s=int(std::lround(255*std::clamp((pos.x()-a.left())/std::max(1,a.width()-1),0.0,1.0)));
        const int v=int(std::lround(255*(1-std::clamp((pos.y()-a.top())/std::max(1,a.height()-1),0.0,1.0))));if(changed)changed(s,v);}
    int h_=0,s_=0,v_=255;
};
// In-dialog drag: the pressed sample owns the mouse until release. No
// system clipboard, external drop payload, or event-loop nesting is needed.
class ColorSample final : public QLabel {
public:
    bool draggable=false;
    std::function<void(QPoint)> moved;
    std::function<void(QPoint)> dropped;
    std::function<void()> cancelled;
    QColor color;
protected:
    void mousePressEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton||!draggable){QLabel::mousePressEvent(e);return;}
        pressed_=true;dragging_=false;start_=e->globalPosition().toPoint();e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!pressed_||!(e->buttons()&Qt::LeftButton)){QLabel::mouseMoveEvent(e);return;}
        const auto pos=e->globalPosition().toPoint();
        if(!dragging_&&(pos-start_).manhattanLength()>=QApplication::startDragDistance()){
            dragging_=true;
            QPixmap swatch(26,26);swatch.fill(Qt::transparent);
            QPainter painter(&swatch);painter.fillRect(1,1,24,24,color);
            painter.setPen(QColor("#e8e9ec"));painter.drawRect(1,1,23,23);painter.end();
            setCursor(QCursor(swatch,13,13));
        }
        if(dragging_&&moved)moved(pos);e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e)override{
        if(e->button()!=Qt::LeftButton||!pressed_){QLabel::mouseReleaseEvent(e);return;}
        const bool commit=dragging_&&draggable;pressed_=false;dragging_=false;
        setCursor(draggable?Qt::OpenHandCursor:Qt::ArrowCursor);
        if(commit&&dropped)dropped(e->globalPosition().toPoint());
        if(cancelled)cancelled();e->accept();
    }
    bool event(QEvent *e)override{
        if((e->type()==QEvent::UngrabMouse||e->type()==QEvent::Hide)&&pressed_){
            pressed_=false;dragging_=false;setCursor(draggable?Qt::OpenHandCursor:Qt::ArrowCursor);
            if(cancelled)cancelled();
        }
        return QLabel::event(e);
    }
private:
    QPoint start_;
    bool pressed_=false,dragging_=false;
};
class ProductColorDialog final : public QDialog {
public:
    ProductColorDialog(QWidget *parent,QString title,QColor initial,FavoriteColors favorites,int first,int count):QDialog(parent),colors_(favorites),first_(first),count_(count){
        setObjectName("productColorDialog");setWindowTitle(title);setModal(true);
        auto *root=new QVBoxLayout(this);auto *field=new ColorField;field_=field;field->setObjectName("colorField");root->addWidget(field,1);
        auto *hueRow=new QHBoxLayout;hueRow->addWidget(new QLabel(QStringLiteral("색상")));hue_=new QSlider(Qt::Horizontal);hue_->setObjectName("colorHue");hue_->setAccessibleName(QStringLiteral("색상"));
        hue_->setRange(0,359);hue_->setStyleSheet("QSlider::groove:horizontal{height:12px;border-radius:5px;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #ff0000,stop:0.167 #ffff00,stop:0.333 #00ff00,stop:0.5 #00ffff,stop:0.667 #0000ff,stop:0.833 #ff00ff,stop:1 #ff0000);} QSlider::handle:horizontal{background:#eeeeee;width:12px;margin:-3px 0;border:1px solid #555;border-radius:4px;}");hueRow->addWidget(hue_,1);root->addLayout(hueRow);
        auto *hexRow=new QHBoxLayout;hexRow->addWidget(new QLabel("HEX"));hex_=new QLineEdit;hex_->setObjectName("colorHex");hex_->setAccessibleName(QStringLiteral("HEX 색상 코드"));hex_->setMaxLength(7);hexRow->addWidget(hex_,1);
        sample_=new ColorSample;sample_->setObjectName("colorSample");sample_->setFixedSize(52,28);
        sample_->setAccessibleName(count_?QStringLiteral("선택 색상 · 즐겨찾기로 끌어서 등록"):QStringLiteral("선택 색상 미리보기"));
        if(count_)sample_->setToolTip(QStringLiteral("이 색상을 아래 즐겨찾기 칸으로 끌어 놓으세요."));
        hexRow->addWidget(sample_);root->addLayout(hexRow);
        if(count_){
            auto *favoriteRow=new QHBoxLayout;root->addWidget(new QLabel(QStringLiteral("즐겨찾기 · 클릭하여 선택 / 끌어서 등록")));
            for(int i=0;i<count_;++i){auto *b=new QPushButton;b->setObjectName(QString("pickerFavorite%1").arg(i));slotButtons_.push_back(b);favoriteRow->addWidget(b);
                connect(b,&QPushButton::clicked,this,[this,i]{setColor(colors_[size_t(first_+i)]);});}
            favoriteRow->addStretch();root->addLayout(favoriteRow);
            sample_->moved=[this](QPoint pos){highlightSlot(slotAt(pos));};
            sample_->dropped=[this](QPoint pos){
                const int i=slotAt(pos);
                if(i>=0&&validHex()){colors_[size_t(first_+i)]=color_;refreshSlots();}
            };
            sample_->cancelled=[this]{highlightSlot(-1);};
        }
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);ok_=buttons->button(QDialogButtonBox::Ok);ok_->setText(QStringLiteral("적용"));ok_->setObjectName("colorApply");
        buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("취소"));buttons->button(QDialogButtonBox::Cancel)->setObjectName("colorCancel");root->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,this,[this]{if(validHex())accept();});connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(hue_,&QSlider::valueChanged,this,[this](int h){h_=h;setHSV(s_,v_);});
        field->changed=[this](int s,int v){setHSV(s,v);};
        connect(hex_,&QLineEdit::textChanged,this,[this](const QString &text){const auto c=pickerHex(text);if(c.isValid()){setColor(c,false);}refreshValidity();});
        setColor(initial.isValid()?initial:QColor(Qt::white));refreshSlots();
    }
    QColor chosen()const{return color_;}
    const FavoriteColors &favorites()const{return colors_;}
private:
    bool validHex()const{return pickerHex(hex_->text()).isValid();}
    void refreshValidity(){
        const bool good=validHex();ok_->setEnabled(good);
        sample_->draggable=count_>0&&good;sample_->color=color_;
        sample_->setCursor(sample_->draggable?Qt::OpenHandCursor:Qt::ArrowCursor);
    }
    int slotAt(QPoint global)const{
        for(int i=0;i<count_;++i){const auto *slot=slotButtons_[size_t(i)];
            if(slot->isVisible()&&slot->rect().contains(slot->mapFromGlobal(global)))return i;}
        return -1;
    }
    void highlightSlot(int i){
        if(hovered_==i)return;hovered_=i;refreshSlots();
        if(i>=0)slotButtons_[size_t(i)]->setStyleSheet("padding:2px;border:2px solid #83b8ec;");
    }
    void setHSV(int s,int v){s_=s;v_=v;color_=QColor::fromHsv(h_,s_,v_);refresh(true);}
    void setColor(QColor c,bool updateHex=true){c.setAlpha(255);color_=c;if(c.hsvHue()>=0)h_=c.hsvHue();s_=c.hsvSaturation();v_=c.value();refresh(updateHex);}
    void refresh(bool updateHex){
        const QSignalBlocker block(hue_);hue_->setValue(h_);field_->setValues(h_,s_,v_);
        if(updateHex){const QSignalBlocker b(hex_);hex_->setText(color_.name().toUpper());}
        sample_->setStyleSheet(QString("background:%1;border:1px solid #929cab;").arg(color_.name()));refreshValidity();
    }
    void refreshSlots(){for(int i=0;i<count_;++i)paletteSwatch(slotButtons_[size_t(i)],colors_[size_t(first_+i)],QStringLiteral("즐겨찾기 %1").arg(i+1));}
    FavoriteColors colors_;int first_,count_,h_=0,s_=0,v_=255;QColor color_;ColorField *field_=nullptr;QSlider *hue_=nullptr;QLineEdit *hex_=nullptr;
    ColorSample *sample_=nullptr;QPushButton *ok_=nullptr;std::vector<QPushButton*> slotButtons_;int hovered_=-1;
};
enum class EditorIcon { Undo, Redo, Left, Center, Right };
static QIcon editorIcon(EditorIcon kind){
    QPixmap pix(40,40);pix.setDevicePixelRatio(2);pix.fill(Qt::transparent);
    QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#e8e9ec"),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if(kind==EditorIcon::Undo||kind==EditorIcon::Redo){
        if(kind==EditorIcon::Redo){p.translate(20,0);p.scale(-1,1);}
        QPainterPath path;path.moveTo(3,7);path.lineTo(11,7);path.cubicTo(19,7,19,17,11,17);
        p.drawPath(path);p.drawLine(QPointF(3,7),QPointF(7.5,2.5));p.drawLine(QPointF(3,7),QPointF(7.5,11.5));
    }else{
        for(int i=0;i<4;++i){const int length=i%2?10:14;
            const int x=kind==EditorIcon::Left?3:kind==EditorIcon::Right?17-length:10-length/2;
            p.drawLine(QPointF(x,4+i*4),QPointF(x+length,4+i*4));
        }
    }
    p.end();return QIcon(pix);
}
class Lab final : public QWidget {
    enum class HistoryAction { Read, Append, Erase };
    struct HistoryTask {
        HistoryAction action=HistoryAction::Read;
        history::Record record;
        history::Catalog expected;
        QSet<QString> ids;
    };
    struct HistoryResult {history::Read read;QString error;bool writeFailed=false;};
public:
    explicit Lab(txt::OutputSchema schema=txt::OutputSchema::Geometry):storageSchema_(schema){
        if(schema==txt::OutputSchema::Geometry)outputGeometry_=output::Geometry{};
        setWindowTitle(QStringLiteral("Studio Prompter PRO 2.0 — 개발용 v0.5.80"));resize(1280,760);
        setMinimumSize(960,540);
        auto *main=new QVBoxLayout(this);main->setContentsMargins(12,10,12,10);main->setSpacing(7);
        auto *headerBar=new QWidget(this);headerBar->setObjectName("productHeader");
        auto *header=new QHBoxLayout(headerBar);header->setContentsMargins(8,5,8,5);header->setSpacing(6);main->addWidget(headerBar);
        auto *brand=new QLabel(QStringLiteral("STUDIO PROMPTER  PRO 2.0"));brand->setObjectName("productBrand");header->addWidget(brand);
        fileStatus_=new QLabel;fileStatus_->setObjectName("fileStatus");fileStatus_->setTextFormat(Qt::PlainText);fileStatus_->setFixedWidth(180);header->addWidget(fileStatus_);header->addStretch();
        auto *menuBar=new QMenuBar(this);main->setMenuBar(menuBar);auto *files=menuBar->addMenu(QStringLiteral("파일"));
        auto action=[&](const QString &label,const char *name,const QKeySequence &shortcut,std::function<void()> fn){
            auto *a=files->addAction(label);a->setObjectName(name);if(!shortcut.isEmpty())a->setShortcut(shortcut);
            connect(a,&QAction::triggered,this,[fn]{if(!QApplication::activeModalWidget())fn();});return a;
        };
        auto *newAction=action(QStringLiteral("새 파일"),"fileNew",QKeySequence(QKeySequence::New),[this]{newFile();});
        auto *openAction=action(QStringLiteral("열기"),"fileOpen",QKeySequence(QKeySequence::Open),[this]{openFile();});
        auto *saveAction=action(QStringLiteral("저장"),"fileSave",QKeySequence(QKeySequence::Save),[this]{saveFile();});
        action(QStringLiteral("다른 이름으로 저장"),"fileSaveAs",QKeySequence(QKeySequence::SaveAs),[this]{saveFileAs(false);});
        action(QStringLiteral("순수 TXT 내보내기"),"fileExport",QKeySequence(),[this]{saveFileAs(true);});
        files->addSeparator();
        action(QStringLiteral("순수 텍스트로 열기 (설정 해석 안 함)"),"fileOpenPlain",QKeySequence(),[this]{openFile(txt::TextEncoding::Unicode,true);});
        action(QStringLiteral("CP949로 열기"),"fileOpenCP949",QKeySequence(),[this]{openFile(txt::TextEncoding::CP949);});
        action(QStringLiteral("EUC-KR로 열기"),"fileOpenEUCKR",QKeySequence(),[this]{openFile(txt::TextEncoding::EUCKR);});
        for(auto *a:{newAction,openAction,saveAction}){
            auto *b=new QPushButton(a->text());b->setObjectName(a->objectName()+"Button");header->addWidget(b);connect(b,&QPushButton::clicked,a,&QAction::trigger);
        }
        auto *settingsButton=new QPushButton(QStringLiteral("설정"));settingsButton->setObjectName("productSettings");header->addWidget(settingsButton);
        monitorButton_=new QPushButton(QStringLiteral("모니터"));monitorButton_->setObjectName("outputMonitor");monitorButton_->setFixedWidth(104);header->addWidget(monitorButton_);
        connect(monitorButton_,&QPushButton::clicked,this,[this]{showMonitorMenu();});
        auto *output=new QPushButton(QStringLiteral("송출 시작"));output->setObjectName("output");output->setProperty("primary",true);header->addWidget(output);
        auto *formatBar=new QWidget(this);formatBar->setObjectName("formatToolbar");
        auto *formatRows=new QVBoxLayout(formatBar);formatRows->setContentsMargins(4,3,4,3);formatRows->setSpacing(3);
        auto *top=new QHBoxLayout;top->setSpacing(4);formatRows->addLayout(top);
        auto *undoButton=new QPushButton(QStringLiteral("↶"));undoButton->setObjectName("undoEdit");undoButton->setToolTip(QStringLiteral("실행 취소 · Ctrl/Cmd+Z"));undoButton->setAccessibleName(QStringLiteral("실행 취소"));undoButton->setEnabled(false);top->addWidget(undoButton);
        auto *redoButton=new QPushButton(QStringLiteral("↷"));redoButton->setObjectName("redoEdit");redoButton->setToolTip(QStringLiteral("다시 실행 · Ctrl/Cmd+Shift+Z"));redoButton->setAccessibleName(QStringLiteral("다시 실행"));redoButton->setEnabled(false);top->addWidget(redoButton);
        auto *font=new QFontComboBox;font->setObjectName("font");font->setMinimumWidth(112);font->setMaximumWidth(210);font->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);top->addWidget(font,1);
        auto *size=new QSpinBox;size->setObjectName("size");size->setRange(12,160);size->setValue(45);top->addWidget(new QLabel(QStringLiteral("크기")));top->addWidget(size);
        auto *bold=new QPushButton(QStringLiteral("굵게"));bold->setObjectName("bold");top->addWidget(bold);
        auto *color=new QPushButton(QStringLiteral("글자색"));color->setObjectName("color");top->addWidget(color);
        auto *geometryRow=new QHBoxLayout;geometryRow->setSpacing(4);formatRows->addLayout(geometryRow);
        auto *spacing=new QDoubleSpinBox;spacing->setObjectName("spacing");spacing->setRange(-10,40);spacing->setSingleStep(.5);geometryRow->addWidget(new QLabel(QStringLiteral("자간")));geometryRow->addWidget(spacing);
        auto *row=new QDoubleSpinBox;row->setObjectName("row");row->setRange(.5,5);row->setValue(1.5);row->setSingleStep(.1);geometryRow->addWidget(new QLabel(QStringLiteral("행간")));geometryRow->addWidget(row);
        auto *blank=new QDoubleSpinBox;blank->setObjectName("blank");blank->setRange(0,10);blank->setValue(DefaultBlankFactor);blank->setSingleStep(.1);blank->setToolTip(QStringLiteral("모든 빈 줄에 적용합니다. 특정 빈 줄은 해당 줄의 줄바꿈을 선택한 뒤 행간으로 조절하세요."));geometryRow->addWidget(new QLabel(QStringLiteral("전체 빈 줄")));geometryRow->addWidget(blank);
        auto *leftAlign=new QPushButton(QStringLiteral("좌"));leftAlign->setObjectName("alignLeft");geometryRow->addWidget(leftAlign);
        auto *center=new QPushButton(QStringLiteral("중앙"));center->setObjectName("alignCenter");geometryRow->addWidget(center);
        auto *rightAlign=new QPushButton(QStringLiteral("우"));rightAlign->setObjectName("alignRight");geometryRow->addWidget(rightAlign);
        auto *actionBar=new QWidget(this);actionBar->setObjectName("colorActionToolbar");
        auto *actionRows=new QVBoxLayout(actionBar);actionRows->setContentsMargins(8,4,8,4);actionRows->setSpacing(3);
        auto *extra=new QHBoxLayout;extra->setSpacing(5);actionRows->addLayout(extra);
        auto *italic=new QPushButton(QStringLiteral("기울임"));italic->setObjectName("italic");extra->addWidget(italic);
        auto *underline=new QPushButton(QStringLiteral("밑줄"));underline->setObjectName("underline");extra->addWidget(underline);
        auto *strike=new QPushButton(QStringLiteral("취소선"));strike->setObjectName("strike");extra->addWidget(strike);
        auto *shade=new QPushButton(QStringLiteral("글자 음영"));shade->setObjectName("shade");extra->addWidget(shade);
        auto *clearShade=new QPushButton(QStringLiteral("음영 없음"));clearShade->setObjectName("clearShade");extra->addWidget(clearShade);
        auto *background=new QPushButton(QStringLiteral("프롬프터 배경"));background->setObjectName("background");extra->addWidget(background);
        auto *pastePlain=new QPushButton(QStringLiteral("텍스트 붙여넣기"));pastePlain->setObjectName("pastePlain");extra->addWidget(pastePlain);
        auto *pasteRich=new QPushButton(QStringLiteral("서식 유지"));pasteRich->setObjectName("pasteRich");pasteRich->setToolTip(QStringLiteral("지원하는 문자 서식만 가져옵니다. 표·이미지·링크·외부 문단 설정은 가져오지 않습니다."));extra->addWidget(pasteRich);
        connect(pastePlain,&QPushButton::clicked,this,[this]{if(workspaceMode_==2)setWorkspaceMode(0);editor_->pasteClipboard(false);});
        connect(pasteRich,&QPushButton::clicked,this,[this]{if(workspaceMode_==2)setWorkspaceMode(0);editor_->pasteClipboard(true);});
        auto *insertMarker=new QPushButton(QStringLiteral("# 마커 삽입"));insertMarker->setObjectName("insertMarker");extra->addWidget(insertMarker);
        auto *markerList=new QPushButton(QStringLiteral("마커 목록"));markerList->setObjectName("markerList");extra->addWidget(markerList);
        connect(insertMarker,&QPushButton::clicked,this,[this]{showMarkerInsert();});
        connect(markerList,&QPushButton::clicked,this,[this]{showMarkerList();});
        // Preserve widget identities and existing signal connections. Move
        // typography decorations to the first row and color actions together.
        int decorationIndex=top->indexOf(bold)+1;
        for(auto *decoration:{italic,underline,strike}){extra->removeWidget(decoration);top->insertWidget(decorationIndex++,decoration);}
        top->removeWidget(color);extra->insertWidget(0,color);
        auto compactDecoration=[](QPushButton *b,const QString &glyph,const QString &name){
            b->setCheckable(true);b->setAutoDefault(false);b->setText(glyph);b->setAccessibleName(name);b->setToolTip(name);
            QFont f=b->font();f.setBold(glyph=="B");f.setItalic(glyph=="I");f.setUnderline(glyph=="U");f.setStrikeOut(glyph=="S");b->setFont(f);
            b->setFixedWidth(34);b->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        };
        compactDecoration(bold,QStringLiteral("B"),QStringLiteral("굵게"));
        compactDecoration(italic,QStringLiteral("I"),QStringLiteral("기울임"));
        compactDecoration(underline,QStringLiteral("U"),QStringLiteral("밑줄"));
        compactDecoration(strike,QStringLiteral("S"),QStringLiteral("취소선"));
        leftAlign->setAccessibleName(QStringLiteral("왼쪽 정렬"));leftAlign->setToolTip(leftAlign->accessibleName());
        center->setAccessibleName(QStringLiteral("가운데 정렬"));center->setToolTip(center->accessibleName());
        rightAlign->setAccessibleName(QStringLiteral("오른쪽 정렬"));rightAlign->setToolTip(rightAlign->accessibleName());
        for(auto *b:{leftAlign,center,rightAlign}){b->setCheckable(true);b->setAutoExclusive(false);}
        background->setAccessibleName(QStringLiteral("프롬프터 배경색"));background->setToolTip(background->accessibleName());background->setText(QStringLiteral("배경"));
        clearShade->setToolTip(QStringLiteral("선택 글자 또는 전체 대본의 글자 음영만 제거합니다."));
        // Favorites stay immediately beside their color tool, never in a separate strip.
        for(int i=0;i<6;++i){auto *b=new QPushButton;b->setObjectName(QString("foregroundFavorite%1").arg(i));favoriteButtons_[size_t(i)]=b;extra->insertWidget(extra->indexOf(color)+1+i,b);}
        paletteSwatch(clearShade,QColor(Qt::white),QStringLiteral("음영 없음"),true);
        for(int i=0;i<4;++i){auto *b=new QPushButton;b->setObjectName(QString("shadeFavorite%1").arg(i));favoriteButtons_[size_t(6+i)]=b;extra->insertWidget(extra->indexOf(clearShade)+1+i,b);}
        auto *shadeRow=new QHBoxLayout;shadeRow->setSpacing(4);actionRows->addLayout(shadeRow);
        // Keep the shade group together; a narrow split may scroll, never stretch controls.
        for(auto *b:{shade,clearShade,favoriteButtons_[6],favoriteButtons_[7],favoriteButtons_[8],favoriteButtons_[9],background}){extra->removeWidget(b);shadeRow->addWidget(b);}
        shadeRow->addStretch();
        auto *editActions=new QHBoxLayout;editActions->setSpacing(4);actionRows->addLayout(editActions);
        for(auto *b:{pastePlain,pasteRich,insertMarker,markerList}){extra->removeWidget(b);editActions->addWidget(b);}
        top->addStretch();geometryRow->addStretch();extra->addStretch();editActions->addStretch();
        auto *alignmentStatus=new QLabel;alignmentStatus->setObjectName("alignmentStatus");alignmentStatus->setTextFormat(Qt::PlainText);
        alignmentStatus->setAlignment(Qt::AlignRight|Qt::AlignVCenter);editActions->addWidget(alignmentStatus);
        // Dedicated full-width status row; no competition with color buttons.
        auto *mixed=new QLabel;mixed->setObjectName("mixedFormat");mixed->setTextFormat(Qt::PlainText);
        mixed->setWordWrap(true);mixed->setMargin(6);
        mixed->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum);
        mixed->setMinimumHeight(QFontMetrics(mixed->font()).lineSpacing()*2+14);
        // Toolbars belong to the editor, not the global workspace. Keep intrinsic
        // button widths and scroll only the tool strip if the split is very narrow.
        for(auto *b:{undoButton,redoButton,leftAlign,center,rightAlign,color,shade,background,pastePlain,pasteRich,insertMarker,markerList})
            b->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);
        for(auto *w:{spacing,row,blank})w->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);
        size->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Fixed);
        const std::array<QPushButton*,5> iconButtons{undoButton,redoButton,leftAlign,center,rightAlign};
        const std::array<EditorIcon,5> icons{EditorIcon::Undo,EditorIcon::Redo,EditorIcon::Left,EditorIcon::Center,EditorIcon::Right};
        for(size_t i=0;i<iconButtons.size();++i){
            auto *b=iconButtons[i];b->setText(QString());b->setIcon(editorIcon(icons[i]));b->setIconSize(QSize(20,20));b->setFixedWidth(36);
        }
        font->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        auto *editorPane=new QWidget;editorPane->setObjectName("editorPane");
        auto *editorLayout=new QVBoxLayout(editorPane);editorLayout->setContentsMargins(0,0,0,0);editorLayout->setSpacing(4);
        auto *toolContent=new QWidget;auto *toolLayout=new QVBoxLayout(toolContent);
        toolLayout->setContentsMargins(0,0,0,0);toolLayout->setSpacing(2);
        toolLayout->addWidget(formatBar);toolLayout->addWidget(actionBar);
        auto *toolScroll=new QScrollArea;toolScroll->setObjectName("editorToolScroll");
        toolScroll->setAccessibleName(QStringLiteral("편집 도구 · 좁은 화면에서 가로 스크롤"));
        toolScroll->setWidgetResizable(true);toolScroll->setFrameShape(QFrame::NoFrame);
        toolScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        toolScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        toolScroll->setWidget(toolContent);toolScroll->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        toolScroll->setMinimumWidth(0);
        toolScroll->setFixedHeight(toolContent->sizeHint().height()+toolScroll->horizontalScrollBar()->sizeHint().height()+4);
        auto *editorHeader=new QWidget;editorHeader->setObjectName("editorPaneHeader");
        auto *editorOptions=new QHBoxLayout(editorHeader);editorOptions->setContentsMargins(8,3,8,3);editorOptions->setSpacing(5);
        auto *editorTitle=new QLabel(QStringLiteral("대본 편집"));editorTitle->setObjectName("paneTitle");editorOptions->addWidget(editorTitle);editorOptions->addStretch();
        auto *findButton=new QPushButton(QStringLiteral("찾기 / 바꾸기"));findButton->setObjectName("showFind");editorOptions->addWidget(findButton);
        followEditorToggle_=new QCheckBox(QStringLiteral("재생 중 편집창 따라가기"));
        followEditorToggle_->setObjectName("followEditor");followEditorToggle_->setChecked(true);
        followEditorToggle_->setToolTip(QStringLiteral("끄면 재생 중 편집창을 자유롭게 스크롤할 수 있습니다. 켜면 현재 읽는 줄을 중앙으로 추적합니다. 정지 중 동기화와 송출에는 영향을 주지 않습니다."));
        editorOptions->addWidget(followEditorToggle_);
        auto *zoom=new QComboBox;zoom->setObjectName("editorZoom");zoom->setAccessibleName(QStringLiteral("편집창 확대"));zoom->setToolTip(QStringLiteral("편집창 표시 배율만 변경합니다. 송출 글자 크기와 대본 서식은 변경하지 않습니다."));
        for(int percent:{50,75,100,125,150,175,200})zoom->addItem(QString::number(percent)+"%",percent);
        zoom->setCurrentIndex(2);editorOptions->addWidget(zoom);editorLayout->addWidget(editorHeader);
        editorLayout->addWidget(toolScroll);editorLayout->addWidget(mixed);
        split_=new QSplitter;split_->setObjectName("workspaceSplit");split_->setChildrenCollapsible(false);split_->setHandleWidth(7);main->addWidget(split_,1);
        editor_=new ScriptEdit;editor_->setAcceptRichText(false);
        QFont start=QApplication::font();start.setPixelSize(45);editor_->document()->setDefaultFont(start);
        editor_->setPlainText(QStringLiteral("안녕하세요. 여러분.\n오늘 방송을 시작하겠습니다.\n\n이 문장은 글자별 서식을 시험하는 문장입니다.\n\n여러분과 함께하는 시간을 소개합니다.\n한글과 English 123을 함께 확인합니다.\n마지막 문장입니다."));
        applyAlignment(*editor_->document(),QTextCursor(editor_->document()),Qt::AlignHCenter);
        editor_->setObjectName("scriptEditor");
        // Startup sample is a baseline, not a user editing operation.
        editor_->document()->clearUndoRedoStacks();editor_->document()->setModified(false);
        connect(editor_,&QTextEdit::undoAvailable,undoButton,&QPushButton::setEnabled);
        connect(editor_,&QTextEdit::redoAvailable,redoButton,&QPushButton::setEnabled);
        connect(undoButton,&QPushButton::clicked,this,[this]{editor_->undo();queueToolbarRefresh();});
        connect(redoButton,&QPushButton::clicked,this,[this]{editor_->redo();queueToolbarRefresh();});
        findPanel_=new QWidget;findPanel_->setObjectName("findPanel");
        auto *findLayout=new QVBoxLayout(findPanel_);findLayout->setContentsMargins(6,2,6,2);findLayout->setSpacing(4);
        auto *queryRow=new QHBoxLayout;findLayout->addLayout(queryRow);
        findQuery_=new QLineEdit;findQuery_->setObjectName("findQuery");findQuery_->setMaxLength(4096);findQuery_->setMinimumWidth(70);
        findQuery_->setPlaceholderText(QStringLiteral("찾을 내용"));findQuery_->setToolTip(QStringLiteral("줄바꿈 무시 기본 ON · 정확한 줄바꿈은 \\n · 역슬래시는 \\\\"));
        queryRow->addWidget(findQuery_,1);
        auto *prevMatch=new QPushButton(QStringLiteral("이전"));prevMatch->setObjectName("findPrevious");queryRow->addWidget(prevMatch);
        auto *nextMatch=new QPushButton(QStringLiteral("다음"));nextMatch->setObjectName("findNext");queryRow->addWidget(nextMatch);
        findCase_=new QCheckBox(QStringLiteral("대소문자"));findCase_->setObjectName("findCase");queryRow->addWidget(findCase_);
        auto *closeFind=new QPushButton(QStringLiteral("닫기"));closeFind->setObjectName("closeFind");queryRow->addWidget(closeFind);
        auto *replaceRow=new QHBoxLayout;findLayout->addLayout(replaceRow);
        findReplacement_=new QLineEdit;findReplacement_->setObjectName("findReplacement");findReplacement_->setMaxLength(4096);findReplacement_->setMinimumWidth(70);
        findReplacement_->setPlaceholderText(QStringLiteral("바꿀 내용 (빈칸: 삭제)"));findReplacement_->setToolTip(findQuery_->toolTip());replaceRow->addWidget(findReplacement_,1);
        auto *replaceOne=new QPushButton(QStringLiteral("바꾸기"));replaceOne->setObjectName("replaceOne");replaceRow->addWidget(replaceOne);
        auto *replaceAll=new QPushButton(QStringLiteral("모두 바꾸기"));replaceAll->setObjectName("replaceAll");replaceRow->addWidget(replaceAll);
        auto *findOptions=new QHBoxLayout;findLayout->addLayout(findOptions);
        findIgnoreBreaks_=new QCheckBox(QStringLiteral("줄바꿈 무시"));findIgnoreBreaks_->setObjectName("findIgnoreBreaks");findIgnoreBreaks_->setChecked(true);
        findIgnoreBreaks_->setToolTip(QStringLiteral("Enter 또는 강제 줄바꿈으로 끊긴 단어도 검색합니다. 띄어쓰기는 유지합니다."));
        findOptions->addWidget(findIgnoreBreaks_);
        findResult_=new QLabel;findResult_->setObjectName("findResult");findResult_->setWordWrap(true);findOptions->addWidget(findResult_,1);
        editorLayout->addWidget(findPanel_);findPanel_->hide();
        editorView_=new EditorZoomView(editor_,editorPane);editorView_->setObjectName("editorZoomView");editorLayout->addWidget(editorView_,1);
        connect(zoom,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,zoom](int index){
            if(index<0)return;
            QScopedValueRollback<bool> guard(syncing_,true);
            editorView_->setPercent(zoom->itemData(index).toInt());
        });
        findRefresh_.setSingleShot(true);findRefresh_.setInterval(120);
        connect(&findRefresh_,&QTimer::timeout,this,[this]{refreshFindResult();});
        auto queueFind=[this]{if(findPanel_->isVisible())findRefresh_.start();};
        connect(findQuery_,&QLineEdit::textChanged,this,queueFind);
        connect(findCase_,&QCheckBox::toggled,this,queueFind);
        connect(findIgnoreBreaks_,&QCheckBox::toggled,this,queueFind);
        connect(editor_,&QTextEdit::selectionChanged,this,queueFind);
        connect(findButton,&QPushButton::clicked,this,[this]{openFind();});
        connect(closeFind,&QPushButton::clicked,this,[this]{findPanel_->hide();findRefresh_.stop();editorView_->focusEditor();});
        connect(prevMatch,&QPushButton::clicked,this,[this]{navigateFind(true);});
        connect(nextMatch,&QPushButton::clicked,this,[this]{navigateFind(false);});
        connect(findQuery_,&QLineEdit::returnPressed,this,[this]{navigateFind(false);});
        auto *previousKey=new QShortcut(QKeySequence(Qt::SHIFT|Qt::Key_Return),findQuery_);previousKey->setContext(Qt::WidgetShortcut);
        connect(previousKey,&QShortcut::activated,this,[this]{navigateFind(true);});
        connect(replaceOne,&QPushButton::clicked,this,[this]{replaceFind(false);});
        connect(replaceAll,&QPushButton::clicked,this,[this]{replaceFind(true);});
        findKey_=new QShortcut(QKeySequence(QKeySequence::Find),this);connect(findKey_,&QShortcut::activated,this,[this]{if(!QApplication::activeModalWidget()&&!QApplication::activePopupWidget())openFind();});
        editorPane_=editorPane;split_->addWidget(editorPane_);
        previewPane_=new QWidget;previewPane_->setObjectName("previewPane");auto *previewLayout=new QVBoxLayout(previewPane_);
        previewLayout->setContentsMargins(0,0,0,0);previewLayout->setSpacing(4);
        auto *previewHeaderBar=new QWidget;previewHeaderBar->setObjectName("previewPaneHeader");
        auto *previewHeader=new QHBoxLayout(previewHeaderBar);previewHeader->setContentsMargins(8,3,8,3);previewHeader->setSpacing(5);
        auto *previewTitle=new QLabel(QStringLiteral("운영 프리뷰"));previewTitle->setObjectName("paneTitle");previewHeader->addWidget(previewTitle);previewHeader->addStretch();
        previewLayout->addWidget(previewHeaderBar);
        auto *view=new QQuickWindow;view->setColor(QColor("#343a44"));previewWindow_=view;preview_=makeSurface(view);
        preview_->setNavigation([this](double delta){previewNavigate(delta);},[this]{return playback_.mode()==Playback::Mode::Paused;});attachMeter(view,preview_,previewMeter_);
        auto *container=QWidget::createWindowContainer(view);container->setMinimumWidth(180);container->setMinimumHeight(100);previewLayout->addWidget(container,1);
        split_->addWidget(previewPane_);split_->setStretchFactor(0,1);split_->setStretchFactor(1,1);split_->setSizes({600,600});
        timeline_=new QSlider(Qt::Horizontal);timeline_->setObjectName("timeline");timeline_->setRange(0,10000);
        auto *timelineStyle=new TimelineStyle;timelineStyle->setParent(timeline_);timeline_->setStyle(timelineStyle);
        auto *seekBar=new QWidget;seekBar->setObjectName("seekBar");
        auto *seekRow=new QHBoxLayout(seekBar);seekRow->setContentsMargins(8,2,8,2);seekRow->setSpacing(8);
        auto *seekTitle=new QLabel(QStringLiteral("진행 위치"));seekTitle->setObjectName("seekTitle");seekRow->addWidget(seekTitle);
        timeline_->setAccessibleName(QStringLiteral("재생 위치"));seekRow->addWidget(timeline_,1);
        progressLabel_=new QLabel(QStringLiteral("0%"));progressLabel_->setObjectName("progressPercent");progressLabel_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        progressLabel_->setFixedWidth(progressLabel_->fontMetrics().horizontalAdvance(QStringLiteral("100%"))+12);
        seekRow->addWidget(progressLabel_);main->addWidget(seekBar);
        auto *transport=new QWidget;transport->setObjectName("transportBar");
        auto *controls=new QHBoxLayout(transport);controls->setContentsMargins(8,4,8,4);controls->setSpacing(6);main->addWidget(transport);
        auto *zero=new QPushButton(QStringLiteral("처음"));zero->setObjectName("transportHome");zero->setAccessibleName(QStringLiteral("처음으로 이동"));controls->addWidget(zero);
        play_=new QPushButton(QStringLiteral("재생"));play_->setObjectName("transportPlay");play_->setProperty("primary",true);play_->setFixedWidth(std::max(84,play_->fontMetrics().horizontalAdvance(QStringLiteral("재생"))+24));controls->addWidget(play_);
        speed_=new QSpinBox;speed_->setRange(0,100);speed_->setObjectName("speed");speed_->setAccessibleName(QStringLiteral("재생 속도"));speed_->setValue(10);controls->addWidget(new QLabel(QStringLiteral("속도")));
        auto *minus=new QPushButton("−");minus->setObjectName("transportSlower");minus->setAccessibleName(QStringLiteral("감속"));minus->setToolTip(QStringLiteral("감속"));
        auto *plus=new QPushButton("+");plus->setObjectName("transportFaster");plus->setAccessibleName(QStringLiteral("가속"));plus->setToolTip(QStringLiteral("가속"));
        controls->addWidget(minus);controls->addWidget(speed_);controls->addWidget(plus);
        auto *lead=new QCheckBox(QStringLiteral("리드선"));lead->setObjectName("lead");lead->setChecked(true);previewHeader->addWidget(lead);
        auto *enter=new QCheckBox(QStringLiteral("↵ Enter"));enter->setObjectName("enter");previewHeader->addWidget(enter);
        auto *mirror=new QCheckBox(QStringLiteral("좌우반전"));mirror->setObjectName("mirror");previewHeader->addWidget(mirror);
        auto *mirrorY=new QCheckBox(QStringLiteral("상하반전"));mirrorY->setObjectName("mirrorY");previewHeader->addWidget(mirrorY);
        controls->addStretch();
        topmostButton_=new QPushButton(QStringLiteral("항상 위"));topmostButton_->setObjectName("outputTopmost");topmostButton_->setCheckable(true);topmostButton_->setAccessibleName(QStringLiteral("송출창 항상 위"));
        controls->addWidget(topmostButton_);connect(topmostButton_,&QPushButton::clicked,this,[this](bool checked){setOutputTopmost(checked);});
        fullscreenButton_=new QPushButton(QStringLiteral("전체화면"));fullscreenButton_->setObjectName("outputFullscreen");fullscreenButton_->setEnabled(false);controls->addWidget(fullscreenButton_);
        fullscreenButton_->setToolTip(QStringLiteral("F11 · 송출창 더블클릭"));
        connect(fullscreenButton_,&QPushButton::clicked,this,[this]{toggleOutputFullscreen();});
        gatherButton_=new QPushButton(QStringLiteral("모으기"));gatherButton_->setObjectName("outputGather");gatherButton_->setEnabled(false);gatherButton_->setToolTip(QStringLiteral("송출창을 운영 화면으로 가져옵니다. 기존 송출 대상 설정은 유지됩니다."));controls->addWidget(gatherButton_);
        connect(gatherButton_,&QPushButton::clicked,this,[this]{gatherOutput();});
        viewModes_=new QButtonGroup(this);viewModes_->setExclusive(true);
        const std::array<QString,3> viewNames{QStringLiteral("분할"),QStringLiteral("편집"),QStringLiteral("프리뷰")};
        for(int i=0;i<3;++i){auto *b=new QPushButton(viewNames[i]);b->setObjectName(QString("viewMode%1").arg(i));b->setCheckable(true);viewModes_->addButton(b,i);controls->addWidget(b);}
        viewModes_->button(0)->setChecked(true);
        connect(viewModes_,&QButtonGroup::idClicked,this,[this](int mode){setWorkspaceMode(mode);});
        readingTimes_=new QWidget;readingTimes_->setObjectName("readingTimes");
        auto *readingLayout=new QVBoxLayout(readingTimes_);readingLayout->setContentsMargins(8,4,8,4);readingLayout->setSpacing(2);
        auto *timeRow=new QHBoxLayout;timeRow->setSpacing(8);readingLayout->addLayout(timeRow);
        const std::array<QString,4> names{QStringLiteral("전체 예상"),QStringLiteral("남은 예상"),QStringLiteral("실제 재생"),QStringLiteral("전체 경과")};
        const std::array<QString,4> colors{"#95b5ed","#95b5ed","#72e5b2","#ffce81"};
        // Reserve the maximum supported five-digit hour field, not just HH:MM:SS.
        for(size_t i=0;i<names.size();++i){
            auto *cell=new QWidget;cell->setObjectName("readingCell");
            auto *column=new QVBoxLayout(cell);column->setContentsMargins(4,0,4,0);column->setSpacing(1);
            readingTitles_[i]=new QLabel(names[i]);readingTitles_[i]->setObjectName(QStringLiteral("readingTitle%1").arg(int(i)));
            readingTitles_[i]->setProperty("readingCaption",true);readingTitles_[i]->setAlignment(Qt::AlignCenter);
            readingValues_[i]=new QLabel(QStringLiteral("00:00:00"));auto *value=readingValues_[i];
            value->setObjectName(QStringLiteral("readingValue%1").arg(int(i)));value->setTextFormat(Qt::PlainText);
            QFont numberFont=value->font();numberFont.setPixelSize(i<2?17:20);numberFont.setBold(true);numberFont.setStyleHint(QFont::Monospace);value->setFont(numberFont);
            const auto fm=value->fontMetrics();int digitWidth=0;
            for(int d=0;d<10;++d)digitWidth=std::max(digitWidth,fm.horizontalAdvance(QString::number(d)));
            value->setFixedWidth(9*digitWidth+2*fm.horizontalAdvance(QStringLiteral(":"))+12);
            value->setAlignment(Qt::AlignCenter);value->setStyleSheet(QStringLiteral("color:%1;").arg(colors[i]));
            value->setAccessibleName(names[i]);column->addWidget(readingTitles_[i]);column->addWidget(value,0,Qt::AlignHCenter);
            timeRow->addWidget(cell,1);
        }
        readingState_=new QLabel;readingState_->setObjectName("readingState");readingState_->setTextFormat(Qt::PlainText);
        readingState_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        readingState_->setFixedHeight(readingState_->fontMetrics().lineSpacing()+4);
        auto *readingFooter=new QHBoxLayout;readingFooter->setSpacing(8);
        readingFooter->addWidget(readingState_,1);
        historyButton_=new QPushButton(QStringLiteral("재생 기록"));historyButton_->setObjectName("readingHistory");
        historyButton_->setToolTip(QStringLiteral("이전 재생 회차 조회 및 삭제 · 최근 500개"));
        readingFooter->addWidget(historyButton_);
        readingLayout->addLayout(readingFooter);
        connect(historyButton_,&QPushButton::clicked,this,[this]{showHistory();});
        readingTimes_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        readingTimes_->setFixedHeight(readingLayout->sizeHint().height()+2);
        readingTimes_->setToolTip(QStringLiteral("예상 시간: 현재 속도로 일정하게 이동한다고 가정한 값입니다. 0은 계산하지 않고 역방향은 처음까지 남은 시간을 표시합니다. 실제 재생은 정·역방향 재생 시간이며 정지·드래그·긴 멈춤은 제외합니다. 전체 경과에는 정지가 포함됩니다. 음성 측정이 아닙니다. 처음에서 시작해 수동 이동·대본 변경 없이 끝에 도달한 회차만 완주입니다."));
        main->addWidget(readingTimes_);
        auto *statusRow=new QHBoxLayout;main->addLayout(statusRow);
        status_=new QLabel;status_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);statusRow->addWidget(status_,1);
        recoveryStatus_=new QLabel(QStringLiteral("자동 복구 대기"));recoveryStatus_->setObjectName("recoveryStatus");recoveryStatus_->setTextFormat(Qt::PlainText);statusRow->addWidget(recoveryStatus_);
        outputNotice_=new QLabel;outputNotice_->setObjectName("outputNotice");outputNotice_->setTextFormat(Qt::PlainText);outputNotice_->hide();statusRow->addWidget(outputNotice_);
        markerNotice_=new QLabel;markerNotice_->setObjectName("markerNotice");markerNotice_->setTextFormat(Qt::PlainText);
        markerNotice_->setMaximumWidth(340);markerNotice_->hide();statusRow->addWidget(markerNotice_);
        markerClock_.start();markerTimer_.setSingleShot(true);markerTimer_.setTimerType(Qt::PreciseTimer);
        connect(&markerTimer_,&QTimer::timeout,this,[this]{
            if(markerOverflow_){
                const auto remaining=markerOverflowUntil_-markerClock_.elapsed();
                if(remaining>0){markerTimer_.start(int(remaining));return;}
                cancelMarkerInput(QStringLiteral("마커 입력 시간 초과"));return;
            }
            if(markerInput_.digits().isEmpty())return;
            const auto remaining=markerInput_.remaining(markerClock_.elapsed());
            if(remaining>0){markerTimer_.start(int(remaining));return;}
            cancelMarkerInput(QStringLiteral("마커 입력 시간 초과"));
        });
        auto *testNotice=new QLabel(QStringLiteral("개발용 · 실제 방송 금지"));testNotice->setObjectName("testNotice");statusRow->addWidget(testNotice);
        auto *diagnosticButton=new QPushButton(QStringLiteral("진단"));diagnosticButton->setObjectName("showDiagnostics");statusRow->addWidget(diagnosticButton);
        diagnostics_=new QWidget(this);diagnostics_->setObjectName("diagnosticsPanel");diagnostics_->hide();
        auto *diagnosticLayout=new QVBoxLayout(diagnostics_);
        keyHint_=new QLabel;keyHint_->setWordWrap(true);diagnosticLayout->addWidget(keyHint_);
        loadLineKeys();loadEditKeys();updateKeyHint();updateEditKeys();
        auto *longText=new QPushButton(QStringLiteral("10만 자 시험 대본"));longText->setObjectName("longText");diagnosticLayout->addWidget(longText);
        connect(diagnosticButton,&QPushButton::clicked,this,[this]{showProductSettings(4);});
        connect(settingsButton,&QPushButton::clicked,this,[this]{showProductSettings();});
        // Keep diagnostics readable/copyable without allowing growing text
        // to consume the preview. The fixed viewport scrolls in both axes.
        metrics_=new QPlainTextEdit;metrics_->setObjectName("diagnosticMetrics");metrics_->setReadOnly(true);
        metrics_->setLineWrapMode(QPlainTextEdit::NoWrap);metrics_->setFocusPolicy(Qt::NoFocus);
        metrics_->setFixedHeight(84);metrics_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);diagnosticLayout->addWidget(metrics_);
        auto *copyMetrics=new QPushButton(QStringLiteral("진단 정보 복사"));copyMetrics->setObjectName("copyMetrics");diagnosticLayout->addWidget(copyMetrics);
        connect(copyMetrics,&QPushButton::clicked,this,[this]{refreshStatus();refreshMetrics();QApplication::clipboard()->setText(QStringLiteral("Engine Lab %1 · Qt %2 · %3\n").arg(QCoreApplication::applicationVersion(),QString::fromLatin1(qVersion()),QGuiApplication::platformName())+status_->text()+"\n"+QStringLiteral("재생 중 편집창 따라가기: %1\n").arg(followEditorToggle_->isChecked()?QStringLiteral("ON"):QStringLiteral("OFF"))+metrics_->toPlainText());});
        connect(longText,&QPushButton::clicked,this,[this]{
            if(QMessageBox::question(diagnostics_->window(),QStringLiteral("시험 대본"),QStringLiteral("현재 대본을 시험 대본으로 교체할까요?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            txt::Script draft;for(int i=0;draft.text.size()<100000;++i)draft.text+=QStringLiteral("%1 번째 문단입니다. 한글과 English 123을 함께 확인합니다. 안정적인 송출을 검증합니다.\n\n").arg(i+1);
            QString why;if(!replaceDraft(draft,true,[this]{return confirmLeave();},why)&&!why.isEmpty())fileError(why);
        });
        // Editor cursor selection remains available when toolbar takes focus.
        auto fmt=[this](const QTextCharFormat &f){applyCharacter(*editor_->document(),editor_->textCursor(),f);};
        connect(font,&QFontComboBox::currentFontChanged,this,[fmt](const QFont &f){QTextCharFormat c;c.setFontFamilies({f.family()});fmt(c);});
        connect(size,qOverload<int>(&QSpinBox::valueChanged),this,[fmt](int v){QTextCharFormat c;c.setProperty(QTextFormat::FontPixelSize,v);fmt(c);});
        connect(bold,&QPushButton::toggled,this,[fmt](bool v){QTextCharFormat c;c.setFontWeight(v?QFont::Bold:QFont::Normal);fmt(c);});
        connect(italic,&QPushButton::toggled,this,[fmt](bool v){QTextCharFormat f;f.setFontItalic(v);fmt(f);});
        connect(underline,&QPushButton::toggled,this,[fmt](bool v){QTextCharFormat f;f.setFontUnderline(v);fmt(f);});
        connect(strike,&QPushButton::toggled,this,[fmt](bool v){QTextCharFormat f;f.setFontStrikeOut(v);fmt(f);});
        connect(color,&QPushButton::clicked,this,[this]{openProductColor(0);});
        connect(shade,&QPushButton::clicked,this,[this]{openProductColor(1);});
        connect(clearShade,&QPushButton::clicked,this,[fmt]{QTextCharFormat f;f.setBackground(QBrush(Qt::NoBrush));fmt(f);});
        connect(background,&QPushButton::clicked,this,[this]{openProductColor(2);});
        for(size_t i=0;i<favoriteButtons_.size();++i)connect(favoriteButtons_[i],&QPushButton::clicked,this,[this,i]{applyProductColor(i<6?0:1,favoriteColors_[i],editor_->textCursor());});
        if(!isolatedRun()){QSettings settings;favoriteColors_=readFavorites(settings);}
        refreshFavoriteButtons();
        connect(spacing,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[fmt](double v){QTextCharFormat c;c.setFontLetterSpacingType(QFont::AbsoluteSpacing);c.setFontLetterSpacing(v);fmt(c);});
        connect(row,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double v){applyRowFactor(*editor_->document(),editor_->textCursor(),v);});
        connect(center,&QPushButton::clicked,this,[this]{applyToolbarAlignment(Qt::AlignHCenter);});
        connect(leftAlign,&QPushButton::clicked,this,[this]{applyToolbarAlignment(Qt::AlignLeft);});
        connect(rightAlign,&QPushButton::clicked,this,[this]{applyToolbarAlignment(Qt::AlignRight);});
        connect(blank,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double v){setBlankFactor(*editor_->document(),v);});
        connect(editor_,&QTextEdit::cursorPositionChanged,this,[this]{queueToolbarRefresh();if(!syncing_&&!visualHistorySignal_&&editorView_->editingFocus())followEditor(editor_->textCursor().position());});
        connect(editor_,&QTextEdit::selectionChanged,this,[this]{queueToolbarRefresh();});
        connect(editor_,&QTextEdit::currentCharFormatChanged,this,[this](const QTextCharFormat &){queueToolbarRefresh();});
        connect(followEditorToggle_,&QCheckBox::toggled,this,[this](bool enabled){
            followElapsed_=0;
            if(enabled&&playback_.mode()!=Playback::Mode::Paused)syncEditorFromPreview(false);
        });
        editor_->userScroll=[this]{followEditorScroll();};
        connect(editor_->verticalScrollBar(),&QScrollBar::sliderMoved,this,[this](int){followEditorScroll();});
        bindDocumentSignals();
        connect(play_,&QPushButton::clicked,this,[this]{pendingFollow_=-1;playback_.toggle();refreshControls();setFocus();});
        connect(zero,&QPushButton::clicked,this,[this]{goStart();setFocus();});
        connect(speed_,qOverload<int>(&QSpinBox::valueChanged),this,[this](int v){playback_.setSpeed(v);refreshControls();});
        connect(minus,&QPushButton::clicked,this,[this]{playback_.adjust(-operatorKeys_.speedSteps[0]);refreshControls();setFocus();});
        connect(plus,&QPushButton::clicked,this,[this]{playback_.adjust(operatorKeys_.speedSteps[0]);refreshControls();setFocus();});
        connect(lead,&QCheckBox::toggled,this,[this](bool v){
            if(storageSchema_==txt::OutputSchema::Geometry){
                auto g=outputGeometry_.value_or(output::Geometry{});g.leadVisible=v;setOutputGeometry(g);
            }else{lead_=v;options();}
        });
        connect(enter,&QCheckBox::toggled,this,[this](bool v){enter_=v;options();});
        connect(mirror,&QCheckBox::toggled,this,[this](bool v){mirror_=v;options();});
        connect(mirrorY,&QCheckBox::toggled,this,[this](bool v){mirrorY_=v;options();});
        output->setToolTip(QStringLiteral("F5 송출 시작/종료 · Esc 송출 종료"));
        connect(output,&QPushButton::clicked,this,[this]{toggleOutput();});
        connect(timeline_,&QSlider::sliderPressed,this,[this]{playback_.noteManualMove();});
        connect(timeline_,&QSlider::valueChanged,this,[this](int v){pendingFollow_=-1;playback_.manualSeek(playback_.end()*v/10000.0);syncEditorFromPreview();refreshDisplay();refreshReadingTimes();});
        if(!isolatedRun()){
            const auto base=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
            if(!base.isEmpty())historyDirectory_=QDir(base).filePath("history-v1");
        }
        // Explicit names for fields whose visible labels are not native buddies.
        const std::pair<const char*,const char*> accessibleControls[]={
            {"font","글꼴"},{"size","글자 크기"},{"spacing","자간"},{"row","행간"},{"blank","전체 빈 줄 간격"},
            {"editorZoomView","대본 편집 확대 영역"},
            {"findQuery","찾을 내용"},{"findReplacement","바꿀 내용"},{"followEditor","재생 중 편집창 따라가기"},
            {"lead","리딩라인 표시"},{"enter","줄바꿈 표시"},{"mirror","좌우 반전"},{"mirrorY","상하 반전"},
            {"productSettings","환경설정"},{"readingHistory","재생 기록"},{"diagnosticMetrics","성능 진단 정보"}
        };
        for(const auto &entry:accessibleControls)if(auto *w=findChild<QWidget*>(QString::fromLatin1(entry.first)))w->setAccessibleName(QString::fromUtf8(entry.second));
        // The editor is owned by the graphics proxy, not the Lab QObject tree.
        editor_->setAccessibleName(QStringLiteral("대본 편집"));
        container->setAccessibleName(QStringLiteral("운영 프리뷰"));
        initializeScreenInventory();
        refreshToolbar();applyPromptBackground(Qt::black);markFileClean();
        connect(&recoveryTimer_,&QTimer::timeout,this,[this]{if(!QApplication::activeModalWidget()||geometrySettingsOpen_)checkpointRecovery();});
        if(!isolatedRun()){QSettings settings;showOutputMarkers_=readMarkerVisibility(settings);}
        setFocusPolicy(Qt::StrongFocus);qApp->installEventFilter(this);
        connect(qApp,&QApplication::focusChanged,this,[this](QWidget *,QWidget *){if(markerPending())cancelMarkerInput();});
        connect(qApp,&QGuiApplication::focusWindowChanged,this,[this](QWindow *){if(markerPending())cancelMarkerInput();});
        changeClock_.start();startLayout();clock_.start();timer_.setTimerType(Qt::PreciseTimer);timer_.setInterval(8);
        connect(&timer_,&QTimer::timeout,this,[this]{tick();});timer_.start();
    }
    // Integration uses real widget slots and isolated temporary files plus the explicit report.
    int integration(QTextStream &log);
    int uiDpiProbe(QTextStream &log){
        // Packaged process uses explicit QT_SCALE_FACTOR. Never touches
        // normal preferences, recovery, presets or reading history.
        bool ok=true;
        auto verify=[&](bool condition,const char *name){log<<(condition?"PASS ":"FAIL ")<<name<<"\n";log.flush();ok=ok&&condition;};
        log<<"UI_DPI_PROBE_BEGIN\n";log.flush();
        const auto before=editor_->toPlainText();const auto original=outputGeometry_;const auto speed=playback_.speed();
        const double requested=qEnvironmentVariable("QT_SCALE_FACTOR").toDouble();
        const double dpr=windowHandle()?windowHandle()->devicePixelRatio():0;
        log<<"UI_DPI requested="<<requested<<" dpr="<<dpr<<"\n";
        verify(requested>=1&&dpr+0.01>=requested,"requested Qt scale reaches actual window");
        for(const auto target:{QSize(960,540),QSize(1280,760),QSize(1920,1080)}){
            resize(target);QCoreApplication::processEvents(QEventLoop::AllEvents,50);
            bool visible=true;
            for(const auto *name:{"productSettings","output","color","shade","clearShade","background","transportPlay","readingHistory","timeline","outputTopmost"}){
                auto *w=findChild<QWidget*>(QString::fromLatin1(name));
                auto *tools=findChild<QScrollArea*>("editorToolScroll");
                if(w&&tools&&tools->isAncestorOf(w))tools->ensureWidgetVisible(w,0,0);
                const bool inside=w&&w->isVisible()&&rect().contains(QRect(w->mapTo(this,QPoint()),w->size()))&&(!tools||!tools->isAncestorOf(w)||tools->viewport()->rect().contains(QRect(w->mapTo(tools->viewport(),QPoint()),w->size())));
                if(!inside){log<<"UI_DPI_CONTROL_OUTSIDE "<<name<<"\n";log.flush();}
                visible=visible&&inside;
            }
            log<<"UI_LOGICAL requested="<<target.width()<<"x"<<target.height()<<" actual="<<width()<<"x"<<height()<<"\n";
            verify(visible,"essential chrome within actual logical window");
        }
        log<<"UI_DPI_SETTINGS_BEGIN\n";log.flush();
        bool seen=false,allPages=false,names=false,marker=false;
        QTimer::singleShot(0,this,[&]{
            auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
            auto *nav=d->findChild<QListWidget*>("settingsNavigation");auto *pages=d->findChild<QStackedWidget*>("settingsPages");
            seen=nav&&pages&&nav->count()==5&&pages->count()==5&&d->findChild<QLabel*>("settingsDpiInfo");
            if(seen){
                d->resize(600,420);allPages=true;
                log<<"UI_DPI_SETTINGS actual="<<d->width()<<"x"<<d->height()<<"\n";log.flush();
                for(int i=0;i<5;++i){nav->setCurrentRow(i);QCoreApplication::processEvents(QEventLoop::AllEvents,20);
                    auto *scroll=qobject_cast<QScrollArea*>(pages->currentWidget());
                    allPages=allPages&&pages->currentIndex()==i&&scroll&&scroll->isVisible()&&scroll->widgetResizable();
                }
                nav->setCurrentRow(0);
                auto *geo=d->findChild<QWidget*>("productGeometryControls");
                auto *ratio=geo?geo->findChild<QComboBox*>("geometryRatio"):nullptr;
                auto *opacity=geo?geo->findChild<QSpinBox*>("geometryLeadOpacity"):nullptr;
                names=ratio&&opacity&&!ratio->accessibleName().isEmpty()&&!opacity->accessibleName().isEmpty()&&!nav->accessibleName().isEmpty();
                auto *m=d->findChild<QCheckBox*>("showOutputMarkers");marker=m&&m->isVisible();
            }
            d->reject();
        });
        showProductSettings();
        verify(seen&&allPages&&names&&marker,"five settings categories scroll and accessible controls");
        verify(editor_->toPlainText()==before&&playback_.speed()==speed&&outputGeometry_&&original&&outputGeometry_->json()==original->json(),"UI navigation preserves document geometry and speed");
        const auto *fontField=findChild<QWidget*>("font");
        verify(fontField&&!fontField->accessibleName().isEmpty()&&editor_&&editor_->accessibleName()==QStringLiteral("대본 편집")&&editorView_->proxy()->widget()==editor_,"main input accessible names including actual embedded editor");
        log<<(ok?"UI_DPI_PASS":"UI_DPI_FAIL")<<"\n";log.flush();return ok?0:1;
    }
    // Normal launches only. CI and smoke never open the user's recovery directory.
    bool startUserRecovery(){
        const auto base=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QString why;
        if(base.isEmpty()){fileError(QStringLiteral("자동 복구 저장 경로를 확인할 수 없습니다."));return false;}
        const auto choose=[this](const txt::RecoveryRead &read){
            QMessageBox box(this);box.setWindowTitle(QStringLiteral("대본 자동 복구"));box.setTextFormat(Qt::PlainText);
            box.setIcon(QMessageBox::Warning);
            QPushButton *restore=nullptr;
            if(read.state==txt::RecoveryState::Ready){
                box.setText(QStringLiteral("저장되지 않은 대본이 발견되었습니다.\n이전 대본: ")+(read.draft.sourceHint.isEmpty()?QStringLiteral("제목 없음"):read.draft.sourceHint));
                box.setInformativeText(QStringLiteral("복구한 대본은 새 파일로 저장해야 합니다. 원본은 변경되지 않습니다."));
                restore=box.addButton(QStringLiteral("대본 복구"),QMessageBox::AcceptRole);
            }else{
                box.setText(QStringLiteral("복구 데이터가 손상되었거나 읽을 수 없습니다.\n")+read.diagnostic);
                box.setInformativeText(QStringLiteral("삭제하지 않으면 복구 파일을 그대로 유지하고 프로그램을 시작하지 않습니다."));
            }
            auto *discard=box.addButton(QStringLiteral("복구 데이터 삭제"),QMessageBox::DestructiveRole);
            auto *cancel=box.addButton(QStringLiteral("취소"),QMessageBox::RejectRole);
            box.setDefaultButton(cancel);box.setEscapeButton(cancel);box.exec();
            if(restore&&box.clickedButton()==restore)return RecoveryChoice::Restore;
            if(box.clickedButton()==discard){
                if(QMessageBox::question(this,QStringLiteral("복구 삭제 확인"),QStringLiteral("저장되지 않은 복구 데이터를 영구 삭제할까요?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)return RecoveryChoice::Discard;
            }
            return RecoveryChoice::Cancel;
        };
        // The startup sample is the only document eligible for this step.
        // A recovered draft subsequently restores its own document settings.
        if(!applyStartupPreset(why)){
            QMessageBox::warning(this,QStringLiteral("시작 프리셋 확인"),QStringLiteral("시작 프리셋을 적용하지 못했습니다. 현재 설정과 저장된 프리셋을 유지합니다.\n")+why);
        }
        if(!attachRecovery(QDir(base).filePath("recovery-v1"),choose,why)){
            if(!why.isEmpty())fileError(why);return false;
        }
        return true;
    }
    // Explicit packaged crash-test mode, never normal startup. The parent
    // creates a unique private temp directory with a test sentinel. No
    // QStandardPaths recovery data or user documents are accessed.
    int recoveryProbe(const QString &root,const QString &mode){
        const auto canonical=QFileInfo(root).canonicalFilePath();
        if(canonical.isEmpty()||!QFileInfo(root).isDir()||QFileInfo(root).isSymLink()||
           txt::readFile(QDir(canonical).filePath("probe.token")).bytes!="studio-prompter-crash-test-v1")return 2;
        const auto dir=QDir(canonical).filePath("recovery");
        const auto sentinel=txt::readFile(QDir(canonical).filePath("original.txt"));
        if(!sentinel.ok()||sentinel.bytes!="original bytes")return 3;
        const auto report=QDir(canonical).filePath(mode+".result");
        auto finish=[&](const QByteArray &result){
            return txt::writeFileAtomic(txt::readFile(report).stamp,result).ok();
        };
        QString why;
        txt::Script fixture;fixture.settings=txt::defaultSettings(storageSchema_);
        output::Geometry probeGeometry;probeGeometry.canvasHeight=720;probeGeometry.marginLeft=1234;probeGeometry.marginRight=1800;
        probeGeometry.leadVisible=false;probeGeometry.leadPosition=3500;probeGeometry.leadColor="#FF2468AC";probeGeometry.leadOpacity=63;
        probeGeometry.startMode="custom";probeGeometry.startPosition=9500;probeGeometry.endMode="top";
        if(storageSchema_==txt::OutputSchema::Geometry)fixture.settings->insert("output",probeGeometry.json());
        fixture.text=QStringLiteral("강제 종료 복구 ABC\n\n마지막 😀");
        fixture.characterRuns={{0,2,QJsonObject{{"foreground","#FFFF3333"}}}};
        fixture.settings->insert("background","#FF123456");
        if(mode=="write"){
            if(!attachRecovery(dir,[](const txt::RecoveryRead &){return RecoveryChoice::Cancel;},why,40))return 4;
            // Simulate a real live dirty document and preserve a source hint.
            if(!installScript(fixture,why))return 5;
            activeFile_=sentinel.stamp;editor_->document()->setModified(true);
            QElapsedTimer deadline;deadline.start();
            while(deadline.elapsed()<10000){
                QCoreApplication::processEvents(QEventLoop::AllEvents,10);
                if(recoveryHasDraft_&&recoveryHandled_==recoveryRevision_)break;
                QThread::msleep(5);
            }
            const auto saved=recovery_->read();
            const auto decoded=decodeCurrentFile(saved.draft.nativeBytes);
            if(saved.state!=txt::RecoveryState::Ready||decoded.kind!=txt::Kind::Native||decoded.script.text!=fixture.text||
               (storageSchema_==txt::OutputSchema::Geometry&&decoded.script.settings->value("output").toObject()!=probeGeometry.json())||
               saved.draft.sourceHint!=sentinel.stamp.path||!finish("READY"))return 6;
            // The parent must kill this process, not request a normal exit.
            return -1;
        }
        if(mode=="restore"){
            if(!attachRecovery(dir,[](const txt::RecoveryRead &){return RecoveryChoice::Restore;},why,40)){
                finish("RESTORE_ERROR "+why.toUtf8());return 7;
            }
            QTextCursor c(editor_->document());c.setPosition(0);c.setPosition(1,QTextCursor::KeepAnchor);
            if(!recoveredDraft_||!sourceProtected_||activeFile_||!dirtyCurrent()||editor_->toPlainText()!=fixture.text||
               c.charFormat().foreground().color()!=QColor("#FF3333")||background_!=QColor("#123456")||
               (storageSchema_==txt::OutputSchema::Geometry&&(!outputGeometry_||outputGeometry_->json()!=probeGeometry.json()||lead_||
                findChild<QCheckBox*>("lead")->isChecked()||playback_.mode()!=Playback::Mode::Paused||(output_&&output_->isVisible())))||
               txt::readFile(sentinel.stamp.path).bytes!="original bytes"||
               persistObserved(sentinel.stamp,false,why)||!finish("RESTORE_PASS"))return 8;
            recoveryTimer_.stop();return 0;
        }
        return 2;
    }
    ~Lab() override{drainHistory();cancelSharpOutput();if(sharpJob_.valid())sharpJob_.wait();powerWatch_.reset();powerLease_.release();recoveryTimer_.stop();timer_.stop();if(recoveryJob_.valid())recoveryJob_.wait();qApp->removeEventFilter(this);QObject::disconnect(qApp,nullptr,this,nullptr);if(output_){QObject::disconnect(output_.get(),nullptr,this,nullptr);outSurface_=nullptr;output_.reset();}worker_.cancel();}
protected:
    void closeEvent(QCloseEvent *e) override{
        if(!confirmLeave()){e->ignore();return;}
        if(!clearRecovery()&&QMessageBox::question(this,QStringLiteral("복구 정리 실패"),QStringLiteral("복구 파일을 정리하지 못했습니다. 복구 파일을 유지한 채 종료할까요?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){e->ignore();return;}
        historyFinalize(history::Boundary::NormalQuit);
        recoveryTimer_.stop();timer_.stop();playback_.pause();stopOutputImmediately();drainHistory();e->accept();
    }
    bool eventFilter(QObject *obj,QEvent *event) override{
        // New output controls are scoped to the operator/preview/output
        // windows, not arbitrary application dialogs or text inputs.
        if(event->type()==QEvent::Expose){
            if(obj==previewWindow_)updateMeterContext(previewWindow_,previewMeter_);
            else if(output_&&obj==output_.get())updateMeterContext(output_.get(),outputMeter_);
        }
        const bool outputEvent=output_&&obj==output_.get()&&output_->isVisible();
        if(markerPending()&&(event->type()==QEvent::MouseButtonPress||event->type()==QEvent::InputMethod||event->type()==QEvent::ApplicationDeactivate))
            cancelMarkerInput();
        if((event->type()==QEvent::KeyPress||event->type()==QEvent::ShortcutOverride)&&markerKeyEvent(obj,static_cast<QKeyEvent*>(event),outputEvent))
            return true;
        if((event->type()==QEvent::KeyPress||event->type()==QEvent::ShortcutOverride)&&editKeyEvent(obj,static_cast<QKeyEvent*>(event)))return true;
#ifdef Q_OS_MACOS
        if(event->type()==QEvent::Close&&outputEvent&&!outputTransition_&&
            (nativeModePending_||nativeFullscreen_||nativeClosePending_)){
            event->ignore();stopOutput();return true;
        }
#endif
        if(event->type()==QEvent::MouseButtonDblClick&&outputEvent){
            auto *mouse=static_cast<QMouseEvent*>(event);
            if(mouse->button()==Qt::LeftButton&&!QApplication::activeModalWidget()&&!QApplication::activePopupWidget()){
                toggleOutputFullscreen();return true;
            }
        }
        if(event->type()==QEvent::KeyPress||event->type()==QEvent::ShortcutOverride){
            auto *k=static_cast<QKeyEvent*>(event);
            const auto key=normalizedShortcut(QKeySequence(k->keyCombination()));
            const bool startOutputKey=operatorKeys_.matches(OperatorAction::Output,key);
            const bool fullscreenKey=operatorKeys_.matches(OperatorAction::Fullscreen,key);
            const bool emergency=k->key()==Qt::Key_Escape&&k->modifiers()==Qt::NoModifier;
            const bool topmostKey=operatorKeys_.matches(OperatorAction::Topmost,key);
            const bool outputKey=startOutputKey||fullscreenKey||topmostKey||emergency;
            if(outputKey){
                auto *target=qobject_cast<QWidget*>(obj);
                auto *focus=QApplication::focusWidget();
                const bool mainEvent=obj==windowHandle()||obj==previewWindow_||
                    (target&&target->window()==this);
                const auto inputWidget=[this](QWidget *w){
                    return w&&(w==editor_||editor_->isAncestorOf(w)||qobject_cast<QTextEdit*>(w)||
                        qobject_cast<QPlainTextEdit*>(w)||qobject_cast<QLineEdit*>(w)||
                        qobject_cast<QAbstractSpinBox*>(w)||qobject_cast<QComboBox*>(w));
                };
                if(QApplication::activeModalWidget()||QApplication::activePopupWidget()||
                   (!outputEvent&&(!mainEvent||editorView_->editingFocus()||inputWidget(target)||inputWidget(focus))))return false;
                if(event->type()==QEvent::ShortcutOverride){if(emergency&&(!output_||!output_->isVisible()))return false;k->accept();return true;}
                // Ignore held key auto-repeat, including output start/stop.
                if(k->isAutoRepeat())return true;
                if(startOutputKey){toggleOutput();return true;}
                if(fullscreenKey){if(output_&&output_->isVisible())toggleOutputFullscreen();return true;}
                if(topmostKey){setOutputTopmost(!outputTopmost_);return true;}
                if(output_&&output_->isVisible()){stopOutput();return true;}
                return false;
            }
        }
        // Switching apps/windows does not interrupt playback.
        if(event->type()!=QEvent::KeyPress&&event->type()!=QEvent::KeyRelease&&event->type()!=QEvent::ShortcutOverride)return QWidget::eventFilter(obj,event);
        auto *e=static_cast<QKeyEvent*>(event);
        if(event->type()==QEvent::KeyRelease)return false; // signed reverse continues after modifier release
        QWidget *f=QApplication::focusWidget();
        // Proxy forwards editing events to the original widget. Guard both
        // focus on the outer view and delivery to the embedded text editor.
        auto *target=qobject_cast<QWidget*>(obj);
        if(editorView_&&editorView_->editingFocus())return false;
        if(target&&(target==editor_||editor_->isAncestorOf(target)))return false;
        if(f&&(qobject_cast<QTextEdit*>(f)||qobject_cast<QPlainTextEdit*>(f)||qobject_cast<QLineEdit*>(f)||qobject_cast<QAbstractSpinBox*>(f)||qobject_cast<QComboBox*>(f)||diagnostics_->isAncestorOf(f)))return false;
        if(QApplication::activeModalWidget()||QApplication::activePopupWidget())return false;
        if(!outputEvent&&obj!=windowHandle()&&obj!=previewWindow_&&(!target||target->window()!=this))return false;
        const auto shortcut=normalizedShortcut(QKeySequence(e->keyCombination()));
        const auto matches=[&](OperatorAction a){return operatorKeys_.matches(a,shortcut);};
        const int lines=lineKeys_.delta(shortcut);
        const bool reverse=matches(OperatorAction::Reverse),start=matches(OperatorAction::Start),play=matches(OperatorAction::Play),
                   slower=matches(OperatorAction::Slower),faster=matches(OperatorAction::Faster),
                   slower2=matches(OperatorAction::Slower2),faster2=matches(OperatorAction::Faster2);
        if(event->type()==QEvent::ShortcutOverride){
            if(reverse||lines||start||play||slower||faster||slower2||faster2){e->accept();return true;}return false;
        }
        if(reverse){pendingFollow_=-1;playback_.protectedDecrease(operatorKeys_.speedSteps[0]);refreshControls();return true;}
        if(lines){moveLines(lines);return true;}
        if(start){if(!e->isAutoRepeat())goStart();return true;}
        if(play){if(!e->isAutoRepeat()){pendingFollow_=-1;playback_.toggle();refreshControls();}return true;}
        if(slower||faster||slower2||faster2){
            const int step=operatorKeys_.speedSteps[(slower2||faster2)?1:0];
            playback_.adjust((slower||slower2)?-step:step);refreshControls();return true;
        }
        return false;
    }
private:
    bool editKeyEvent(QObject *obj,QKeyEvent *event){
        if(!editor_||!editorView_||QApplication::activeModalWidget()||QApplication::activePopupWidget())return false;
        auto *w=qobject_cast<QWidget*>(obj);
        // Only the script editor/proxy. Find fields, settings, dialogs and
        // output have their normal native editing/key behavior.
        if(!w||!(w==editor_||editor_->isAncestorOf(w)||
            ((w==editorView_||w==editorView_->viewport())&&editorView_->editingFocus())))return false;
        const auto key=normalizedShortcut(QKeySequence(event->keyCombination()));
        for(size_t i=size_t(EditAction::Undo);i<firstFormatAction;++i){
            if(!editKeys_.changed(i))continue; // native default Qt editing path
            const bool match=key==normalizedShortcut(editKeys_.keys[i]);
            bool old=key==normalizedShortcut(QKeySequence(editStandards[i]));
            for(const auto &k:QKeySequence::keyBindings(editStandards[i]))old|=key==normalizedShortcut(k);
            if(!match&&!old)continue;
            event->accept();
            if(event->type()==QEvent::ShortcutOverride||!match||event->isAutoRepeat())return true;
            switch(EditAction(i)){
            case EditAction::Undo:editor_->undo();queueToolbarRefresh();break;
            case EditAction::Redo:editor_->redo();queueToolbarRefresh();break;
            case EditAction::Cut:editor_->cut();break;
            case EditAction::Copy:editor_->copy();break;
            case EditAction::Paste:editor_->pasteClipboard(false);break;
            case EditAction::SelectAll:editor_->selectAll();break;
            default:break;
            }
            return true;
        }
        for(size_t i=firstFormatAction;i<editKeys_.keys.size();++i){
            const auto &binding=editKeys_.keys[i];
            if(binding.isEmpty()||key!=normalizedShortcut(binding))continue;
            event->accept();
            if(event->type()==QEvent::ShortcutOverride||event->isAutoRepeat())return true;
            // Same formatting command/selection semantics as the actual toolbar.
            // Refresh immediately in case the queued caret update has not fired.
            refreshToolbar();
            if(auto *b=findChild<QPushButton*>(formatButtonNames[i-firstFormatAction]))b->click();
            queueToolbarRefresh();return true;
        }
        // A remapped/unassigned formatting default must not fall through to
        // a native QTextEdit formatting path. Do not intercept any legacy
        // key owned by another file/editor/operating action.
        for(size_t i=firstFormatAction;i<editKeys_.keys.size();++i){
            if(key!=normalizedShortcut(defaultEditKey(i)))continue;
            for(const auto &binding:editKeys_.keys)if(!binding.isEmpty()&&key==normalizedShortcut(binding))return false;
            for(const auto &binding:operatorKeys_.keys)if(!binding.isEmpty()&&key==normalizedShortcut(binding))return false;
            for(const auto &binding:lineKeys_.keys)if(key==normalizedShortcut(binding))return false;
            for(auto standard:editStandards)for(const auto &binding:QKeySequence::keyBindings(standard))if(key==normalizedShortcut(binding))return false;
            event->accept();return true;
        }
        return false;
    }
    bool markerPending()const{return markerOverflow_||!markerInput_.digits().isEmpty();}
    void markerMessage(const QString &message){
        markerNotice_->setToolTip(message);
        markerNotice_->setText(markerNotice_->fontMetrics().elidedText(message,Qt::ElideRight,330));
        markerNotice_->setVisible(!message.isEmpty());
    }
    void cancelMarkerInput(const QString &message={}){
        markerInput_.cancel();markerOverflow_=false;markerOverflowUntil_=0;markerTimer_.stop();markerMessage(message);
    }
    bool markerControlScope(QObject *obj,bool outputEvent)const{
        if(QApplication::activeModalWidget()||QApplication::activePopupWidget()||nativeClosePending_)return false;
        if(outputEvent)return true;
        auto *target=qobject_cast<QWidget*>(obj);auto *focus=QApplication::focusWidget();
        const auto inputWidget=[this](QWidget *w){
            return w&&(w==editorView_||w==editor_||editor_->isAncestorOf(w)||editorView_->isAncestorOf(w)||
                qobject_cast<QTextEdit*>(w)||qobject_cast<QPlainTextEdit*>(w)||qobject_cast<QLineEdit*>(w)||
                qobject_cast<QAbstractSpinBox*>(w)||qobject_cast<QComboBox*>(w)||qobject_cast<QKeySequenceEdit*>(w));
        };
        return (obj==windowHandle()||obj==previewWindow_||(target&&target->window()==this))&&
            !editorView_->editingFocus()&&!inputWidget(target)&&!inputWidget(focus);
    }
    static bool readMarkerVisibility(QSettings &settings){
        return settings.value("OutputMarkersV1/visibility","hide").toString()==QStringLiteral("show");
    }
    static bool writeMarkerVisibility(QSettings &settings,bool show){
        settings.setValue("OutputMarkersV1/visibility",show?QStringLiteral("show"):QStringLiteral("hide"));
        settings.sync();return settings.status()==QSettings::NoError;
    }
    void applyMarkerVisibility(bool show){
        showOutputMarkers_=show;if(outSurface_)outSurface_->setHideMarkers(!show);
    }
    bool setMarkerVisibility(bool show){
        if(show==showOutputMarkers_)return true;
        if(!isolatedRun()){QSettings settings;if(!writeMarkerVisibility(settings,show))return false;}
        applyMarkerVisibility(show);return true;
    }
    bool insertMarkerAt(const QString &number,int offset,quint64 expectedRevision){
        if(number.isEmpty()||number.size()>64){
            markerMessage(QStringLiteral("마커 번호는 1~64자리 숫자를 입력하세요"));return false;
        }
        for(const auto c:number)if(c<u'0'||c>u'9'){
            markerMessage(QStringLiteral("마커 번호는 숫자만 입력하세요"));return false;
        }
        auto *doc=editor_->document();
        if(expectedRevision!=revision_||editor_->isReadOnly()||offset<0||offset>=doc->characterCount()||
            qint64(doc->characterCount())-1+number.size()+3>txt::MaxTextUnits){
            markerMessage(QStringLiteral("대본 변경 또는 문서 한도 · 마커 삽입 취소"));return false;
        }
        const auto block=doc->findBlock(offset);
        const auto token=block.isValid()?markers::readingInsertion(block.text(),offset-block.position(),number):std::optional<QString>{};
        if(!token){markerMessage(QStringLiteral("본문을 바꾸지 않고 마커를 넣을 수 없는 위치입니다. 숫자 또는 기존 마커 밖으로 커서를 이동하세요."));return false;}
        if(workspaceMode_==2)setWorkspaceMode(0);
        QTextCursor c(doc);c.setPosition(offset);c.beginEditBlock();c.insertText(*token);c.endEditBlock();
        editor_->setTextCursor(c);editor_->ensureCursorVisible();editorView_->focusEditor();queueToolbarRefresh();
        markerMessage(QStringLiteral("마커 #%1 삽입").arg(number));return true;
    }
    void showMarkerInsert(){
        cancelMarkerInput();
        const auto cursor=editor_->textCursor();const int offset=cursor.selectionEnd();const auto rev=revision_;
        QInputDialog dialog(this);dialog.setObjectName("markerInsertDialog");dialog.setWindowTitle(QStringLiteral("마커 삽입"));
        dialog.setLabelText(QStringLiteral("번호 입력 (숫자 1~64자리) · 선택한 글자는 유지합니다."));
        dialog.setInputMode(QInputDialog::TextInput);dialog.setTextValue("1");
        if(dialog.exec()==QDialog::Accepted)insertMarkerAt(dialog.textValue(),offset,rev);
    }
    void showMarkerList(){
        cancelMarkerInput();
        const auto rev=revision_;
        QDialog dialog(this);dialog.setObjectName("markerListDialog");dialog.setWindowTitle(QStringLiteral("마커 목록"));dialog.resize(610,420);
        auto *layout=new QVBoxLayout(&dialog);
        auto *status=new QLabel;status->setTextFormat(Qt::PlainText);status->setWordWrap(true);layout->addWidget(status);
        auto *view=new QListView(&dialog);view->setObjectName("markerOccurrences");view->setUniformItemSizes(true);view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        try{
            const auto source=editor_->toPlainText();
            if(markerIndexRevision_!=rev){markerIndex_=markers::Index::scan(source);markerIndexRevision_=rev;}
            auto *model=new MarkerListModel(source,markerIndex_,view);view->setModel(model);layout->addWidget(view,1);
            status->setText(model->rowCount()?QStringLiteral("%1개 · 원하는 위치를 클릭하면 이동하고 일시정지합니다.").arg(model->rowCount()):QStringLiteral("마커가 없습니다."));
            auto activate=[&,model](const QModelIndex &item){
                const auto occurrence=model->occurrence(item);
                if(occurrence&&jumpToMarker(occurrence->number,rev,occurrence->offset))dialog.accept();
                else status->setText(markerNotice_->toolTip());
            };
            connect(view,&QListView::clicked,&dialog,activate);connect(view,&QListView::activated,&dialog,activate);
            auto *close=new QDialogButtonBox(QDialogButtonBox::Close);layout->addWidget(close);connect(close,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            dialog.exec();setFocus();
        }catch(const std::exception &){markerMessage(QStringLiteral("마커 목록 확인 실패"));}
    }
    bool jumpToMarker(const QString &number,quint64 inputRevision,std::optional<int> occurrence={}){
        // Refuse stale or partial geometry. Never queue a jump that might
        // unexpectedly execute after the operator edits or replaces a script.
        if(inputRevision!=revision_||!snapshot_||snapshot_->generation!=revision_||
            !snapshot_->rasterComplete||worker_.busy()||layoutDirty_||!layoutError_.isEmpty()){
            markerMessage(QStringLiteral("최신 대본 계산 후 마커 번호를 다시 입력하세요"));return false;
        }
        try{
            // Lazy value index, once per accepted document revision. No
            // per-frame scanning or work for users who never navigate cues.
            if(markerIndexRevision_!=revision_){
                markerIndex_=markers::Index::scan(editor_->toPlainText());markerIndexRevision_=revision_;
            }
            auto marker=markerIndex_.first(number);
            if(occurrence){
                const auto &entries=markerIndex_.entries();
                const auto it=std::lower_bound(entries.cbegin(),entries.cend(),*occurrence,[](const markers::Marker &m,int offset){return m.offset<offset;});
                if(it==entries.cend()||it->offset!=*occurrence||it->number!=number)marker.reset();
                else marker=*it;
            }
            if(!marker){markerMessage(QStringLiteral("마커 #%1 없음").arg(number));return false;}
            const auto position=snapshot_->markerPositionFor(marker->offset);
            if(!position||!snapshot_->viewportReady(*position)){
                markerMessage(QStringLiteral("마커 이동 영역 확인 필요"));return false;
            }
            pendingFollow_=-1;playback_.pause();playback_.manualSeek(*position);
            // Explicit marker navigation selects its exact UTF-16 source
            // offset, even if a custom startY differs from the reading lead.
            {
                QScopedValueRollback<bool> guard(syncing_,true);
                QTextCursor cursor(editor_->document());cursor.setPosition(marker->offset);editor_->setTextCursor(cursor);
                auto *bar=editor_->verticalScrollBar();
                const int delta=editor_->cursorRect(cursor).center().y()-editor_->viewport()->height()/2;
                bar->setValue(std::clamp(bar->value()+delta,bar->minimum(),bar->maximum()));
            }
            refreshDisplay();refreshControls();
            const int duplicates=markerIndex_.count(number);
            markerMessage(duplicates>1?(occurrence?QStringLiteral("마커 #%1 중복 %2개 · 선택 위치로 이동"):QStringLiteral("마커 #%1 중복 %2개 · 첫 번째로 이동")).arg(number).arg(duplicates):
                QStringLiteral("마커 #%1 이동 · 정지").arg(number));
            return true;
        }catch(const std::exception &){
            markerMessage(QStringLiteral("마커 확인 실패 · 다시 입력하세요"));return false;
        }
    }
    bool markerKeyEvent(QObject *obj,QKeyEvent *key,bool outputEvent){
        if(!markerControlScope(obj,outputEvent)){
            if(key->type()==QEvent::KeyPress&&markerPending())cancelMarkerInput();
            return false;
        }
        const bool plain=(key->modifiers()&~Qt::KeypadModifier)==Qt::NoModifier;
        const int code=key->key();
        const bool digit=plain&&code>=Qt::Key_0&&code<=Qt::Key_9;
        const bool enter=plain&&(code==Qt::Key_Return||code==Qt::Key_Enter);
        const bool escape=plain&&code==Qt::Key_Escape;
        const bool relevant=digit||(markerPending()&&(enter||escape));
        if(key->type()==QEvent::ShortcutOverride){
            if(relevant){key->accept();return true;}return false;
        }
        if(!relevant){
            if(markerPending())cancelMarkerInput();
            return false;
        }
        // Never append held keys or submit a repeated Enter/Escape.
        if(key->isAutoRepeat())return true;
        const auto now=markerClock_.elapsed();
        if(digit){
            if(markerOverflow_&&now>=markerOverflowUntil_)cancelMarkerInput();
            if(markerOverflow_){markerOverflowUntil_=now+markers::JumpInput::TimeoutMs;markerTimer_.start(int(markers::JumpInput::TimeoutMs));return true;}
            markerInput_.expire(now);
            if(markerInput_.digits().isEmpty())markerInputRevision_=revision_;
            if(!markerInput_.append(QChar(ushort('0'+code-Qt::Key_0)),now)){
                markerOverflow_=true;markerOverflowUntil_=now+markers::JumpInput::TimeoutMs;markerMessage(QStringLiteral("마커 번호 64자리 초과 · 입력 취소"));
            }else markerMessage(QStringLiteral("마커 #%1 · Enter 이동 / Esc 취소").arg(markerInput_.digits()));
            markerTimer_.start(int(markers::JumpInput::TimeoutMs));return true;
        }
        if(escape){cancelMarkerInput(QStringLiteral("마커 입력 취소"));return true;}
        const auto number=markerOverflow_?std::optional<QString>{}:markerInput_.submit(now);
        const auto rev=markerInputRevision_;
        cancelMarkerInput();
        if(number)jumpToMarker(*number,rev);
        else markerMessage(QStringLiteral("마커 입력 취소 · 번호를 다시 입력하세요"));
        return true;
    }
    void bindDocumentSignals(){
        auto *doc=editor_->document();
        connect(doc,&QTextDocument::modificationChanged,this,[this](bool){refreshFileStatus();});
        connect(doc,&QTextDocument::contentsChange,this,[this](int at,int removed,int added){
            if(snapshot_&&removed!=added)edits_.append(TextEdit{at,removed,added});
        });
        connect(doc,&QTextDocument::contentsChanged,this,[this]{
            playback_.noteDocumentChange();
            ++recoveryRevision_;
            if(visualHistorySignal_)visualHistorySignal_=false;
            else invalidateLayout();
            queueToolbarRefresh();
            if(findPanel_->isVisible())findRefresh_.start();
        });
    }
    txt::DocumentBaseline currentBaseline()const{
        if(storageSchema_==txt::OutputSchema::Geometry)
            return txt::liveBaseline(*editor_->document(),background_,outputGeometry_.value_or(output::Geometry{}));
        return txt::liveBaseline(*editor_->document(),background_);
    }
    txt::CaptureResult captureCurrentScript()const{
        return txt::captureDocument(*editor_->document(),currentBaseline(),background_,storageSchema_);
    }
    txt::DecodeResult decodeCurrentFile(const QByteArray &bytes,bool forcePlain=false,txt::TextEncoding encoding=txt::TextEncoding::Unicode)const{
        auto decoded=txt::decodeExternal(bytes,forcePlain,encoding,storageSchema_);
        if(decoded.kind==txt::Kind::LegacyNeedsConversion)decoded=txt::importLegacy(bytes,encoding,storageSchema_);
        return decoded;
    }
    void syncGeometryLead(){
        if(storageSchema_!=txt::OutputSchema::Geometry||!outputGeometry_)return;
        lead_=outputGeometry_->leadVisible;
        if(auto *toggle=findChild<QCheckBox*>("lead")){const QSignalBlocker block(toggle);toggle->setChecked(lead_);}
    }
    // Internal memory-only path. Caller must handle file lifecycle/dirty
    // confirmation in phase 05-04 before invoking this on real user files.
    bool installScript(const txt::Script &script,QString &diagnostic){
        auto staged=txt::stageDocument(script,currentBaseline(),storageSchema_);
        if(!staged.ok()){diagnostic=staged.diagnostic;return false;}
        // No visible mutation before validation succeeds. Discard unrelated
        // layout generations and clear both old scene graphs on replacement.
        QScopedValueRollback<bool> guard(syncing_,true);
        auto *old=editor_->document();
        QObject::disconnect(old,nullptr,this,nullptr);
        cancelMarkerInput();markerIndex_=markers::Index{};markerIndexRevision_=0;
        historyFinalize(history::Boundary::ConfirmedReplacement);
        playback_.reset();playback_.setEnd(0);followElapsed_=0;pendingFollow_=-1;
        invalidateLayout();snapshot_.reset();displaySnapshot_.reset();priorityView_.reset();
        edits_.clear();displayPosition_=0;layoutError_.clear();visualHistorySignal_=false;
        preview_->setSnapshot({});preview_->setPosition(0);
        if(outSurface_){outSurface_->setSnapshot({});outSurface_->setPosition(0);}
        auto *doc=staged.document.release();doc->setParent(editor_);
        editor_->setDocument(doc);
        bindDocumentSignals();
        QTextCursor start(doc);editor_->setTextCursor(start);
        editor_->verticalScrollBar()->setValue(editor_->verticalScrollBar()->minimum());
        doc->clearUndoRedoStacks();doc->setModified(false);
        findChild<QPushButton*>("undoEdit")->setEnabled(false);
        findChild<QPushButton*>("redoEdit")->setEnabled(false);
        if(storageSchema_==txt::OutputSchema::Geometry){outputGeometry_=staged.geometry;syncGeometryLead();}
        applyPromptBackground(staged.background);
        findRefresh_.stop();refreshFindResult();refreshToolbar();refreshControls();
        ++recoveryRevision_;diagnostic.clear();startLayout();return true;
    }
    // File lifecycle state belongs to this live document. All destructive
    // actions pass a guard; file errors cannot change path or clean history.
    QByteArray scriptDigest()const{
        const auto captured=captureCurrentScript();
        if(!captured.ok())return {};
        const auto encoded=txt::encode(captured.script,true,storageSchema_);
        return encoded.ok()?QCryptographicHash::hash(encoded.bytes,QCryptographicHash::Sha256):QByteArray{};
    }
    bool dirtyCurrent()const{
        if(editor_->document()->isModified()||cleanDigest_.isEmpty())return true;
        return scriptDigest()!=cleanDigest_;
    }
    void refreshFileStatus(){
        if(!fileStatus_||!editor_)return;
        const QString name=activeFile_?QFileInfo(activeFile_->path).fileName():recoveredDraft_?QStringLiteral("복구된 대본"):QStringLiteral("제목 없음");
        const bool dirty=editor_->document()->isModified()||cleanDigest_.isEmpty();
        const QString full=name+(dirty?QStringLiteral(" *"):QString())+(sourceProtected_?QStringLiteral(" · 원본 보호"):QString());
        fileStatus_->setText(fileStatus_->fontMetrics().elidedText(full,Qt::ElideMiddle,fileStatus_->width()));
        fileStatus_->setToolTip((activeFile_?activeFile_->path:name)+(dirty?QStringLiteral("\n저장되지 않은 변경 사항"):QString())+(sourceProtected_?QStringLiteral("\n다른 이름으로 저장만 허용"):QString()));
    }
    void markFileClean(){
        cleanDigest_=scriptDigest();editor_->document()->setModified(false);refreshFileStatus();
    }
    static bool sameDestination(const QString &a,const QString &b){
        // Conservative case-insensitive alias refusal on supported desktops.
        return !a.isEmpty()&&!b.isEmpty()&&a.compare(b,Qt::CaseInsensitive)==0;
    }
    void fileError(const QString &why){
        QMessageBox::warning(this,QStringLiteral("파일 처리 실패"),QStringLiteral("현재 대본은 유지됩니다.\n\n")+why);
    }
    bool persistObserved(const txt::FileStamp &observed,bool plain,QString &why){
        auto expected=observed;
        if(historyDestination(observed.path)||recoveryDestination(observed.path)||sameDestination(recoveredHint_,observed.path)){
            why=QStringLiteral("기록·복구 저장소 또는 복구 이전 원본에는 저장할 수 없습니다. 다른 경로를 선택하세요.");return false;
        }
        if(activeFile_&&sameDestination(activeFile_->path,observed.path)){
            if(plain||sourceProtected_){why=QStringLiteral("현재 원본 파일을 덮어쓸 수 없습니다. 다른 경로를 선택하세요.");return false;}
            // Save As must not be an escape hatch around a stale source stamp.
            expected=*activeFile_;
        }
        txt::EncodeResult encoded;
        QByteArray canonicalDigest;
        if(plain)encoded=txt::exportPlainDocument(*editor_->document());
        else {
            auto cap=captureCurrentScript();
            if(!cap.ok()){why=cap.diagnostic;return false;}
            const auto canonical=txt::encode(cap.script,true,storageSchema_);
            if(!canonical.ok()){why=canonical.diagnostic;return false;}
            canonicalDigest=QCryptographicHash::hash(canonical.bytes,QCryptographicHash::Sha256);
            encoded=storageSchema_==txt::OutputSchema::Geometry?txt::encodeEditable(cap.script):canonical;
        }
        if(!encoded.ok()){why=encoded.diagnostic;return false;}
        const auto written=txt::writeFileAtomic(expected,encoded.bytes);
        if(!written.ok()){
            why=(written.status==txt::WriteStatus::Conflict?QStringLiteral("파일이 외부에서 변경 또는 삭제되었습니다. 다른 이름으로 저장하세요.\n"):QString())+written.diagnostic;return false;
        }
        if(!plain){activeFile_=written.stamp;sourceProtected_=false;recoveredDraft_=false;recoveredHint_.clear();cleanDigest_=canonicalDigest;editor_->document()->setModified(false);refreshFileStatus();clearRecovery();}
        why.clear();return true;
    }
    bool saveFileAs(bool plain){
        if(plain&&QMessageBox::question(this,QStringLiteral("순수 TXT 내보내기"),QStringLiteral("텍스트만 저장합니다. 서식과 설정은 제외되며 현재 대본과 저장 상태는 유지됩니다."))!=QMessageBox::Yes)return false;
        const auto filename=txt::suggestedScriptName(editor_->toPlainText(),QDateTime::currentDateTime());
        const QString suggested=activeFile_?QDir(QFileInfo(activeFile_->path).absolutePath()).filePath(filename):filename;
        QString path=QFileDialog::getSaveFileName(this,plain?QStringLiteral("순수 TXT 내보내기"):QStringLiteral("다른 이름으로 저장"),suggested,QStringLiteral("텍스트 파일 (*.txt)"),nullptr,QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty())return false;
        if(QFileInfo(path).suffix().isEmpty())path+=".txt";
        const auto observed=txt::readFile(path);
        if(observed.stamp.state==txt::FileState::Error){fileError(observed.diagnostic);return false;}
        if(activeFile_&&sameDestination(activeFile_->path,observed.stamp.path)&&(plain||sourceProtected_)){fileError(QStringLiteral("원본과 다른 경로를 선택하세요."));return false;}
        if(observed.stamp.state==txt::FileState::Present&&QMessageBox::question(this,QStringLiteral("덮어쓰기 확인"),QStringLiteral("다음 파일을 교체할까요?\n")+observed.stamp.path,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return false;
        QString why;if(!persistObserved(observed.stamp,plain,why)){fileError(why);return false;}
        return true;
    }
    bool saveFile(){
        if(!activeFile_||sourceProtected_)return saveFileAs(false);
        QString why;if(!persistObserved(*activeFile_,false,why)){fileError(why);return false;}return true;
    }
    bool confirmLeave(){
        if(!dirtyCurrent())return true;
        const auto decision=QMessageBox::warning(this,QStringLiteral("저장되지 않은 대본"),QStringLiteral("현재 대본의 변경 사항을 저장할까요?"),QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel);
        return decision==QMessageBox::Discard||(decision==QMessageBox::Save&&saveFile());
    }
    bool replaceDraft(const txt::Script &draft,bool dirty,const std::function<bool()> &permit,QString &why){
        why.clear();
        if(!permit())return false;
        if(!installScript(draft,why))return false;
        activeFile_.reset();sourceProtected_=false;recoveredDraft_=false;recoveredHint_.clear();markFileClean();clearRecovery();
        if(dirty){editor_->document()->setModified(true);++recoveryRevision_;}
        refreshFileStatus();return true;
    }
    void newFile(){
        QString why;txt::Script empty;
        if(!replaceDraft(empty,false,[this]{return confirmLeave();},why)&&!why.isEmpty())fileError(why);
    }
    bool loadObserved(const txt::FileRead &observed,const txt::DecodeResult &decoded,bool protect,const std::function<bool()> &permit,QString &why){
        why.clear();
        if(!observed.ok()||!decoded.ok()){why=observed.ok()?decoded.diagnostic:observed.diagnostic;return false;}
        if(historyDestination(observed.stamp.path)||recoveryDestination(observed.stamp.path)){why=QStringLiteral("기록·복구 저장소는 일반 파일로 열 수 없습니다.");return false;}
        // Preflight before prompting to abandon the current document.
        {
            const auto stage=txt::stageDocument(decoded.script,currentBaseline(),storageSchema_);
            if(!stage.ok()){why=stage.diagnostic;return false;}
        }
        if(!permit())return false;
        const auto again=txt::readFile(observed.stamp.path);
        if(!again.ok()||!txt::sameStamp(observed.stamp,again.stamp)){why=QStringLiteral("파일이 열기 도중 변경되었습니다. 다시 열어 주세요.");return false;}
        if(!installScript(decoded.script,why))return false;
        activeFile_=observed.stamp;sourceProtected_=protect;recoveredDraft_=false;recoveredHint_.clear();markFileClean();clearRecovery();return true;
    }
    void openFile(txt::TextEncoding encoding=txt::TextEncoding::Unicode,bool forcePlain=false){
        const auto path=QFileDialog::getOpenFileName(this,QStringLiteral("TXT 파일 열기"),activeFile_?activeFile_->path:QString(),QStringLiteral("텍스트 파일 (*.txt);;모든 파일 (*)"));
        if(!path.isEmpty())openFilePath(path,encoding,forcePlain);
    }
    // Native picker and the shared live controller are separate so integration
    // can use private paths without bypassing review, validation or dirty guards.
    bool openFilePath(const QString &path,txt::TextEncoding encoding=txt::TextEncoding::Unicode,bool forcePlain=false){
        const auto observed=txt::readFile(path);
        if(!observed.ok()){fileError(observed.diagnostic.isEmpty()?QStringLiteral("파일을 읽을 수 없습니다."):observed.diagnostic);return false;}
        auto decoded=decodeCurrentFile(observed.bytes,forcePlain,encoding);
        if(!decoded.ok()){fileError(decoded.diagnostic+QStringLiteral("\n파일 메뉴에서 인코딩 또는 순수 텍스트 열기를 명시적으로 선택할 수 있습니다."));return false;}
        const bool protect=forcePlain||encoding!=txt::TextEncoding::Unicode||decoded.kind!=txt::Kind::Native;
        if(protect||!decoded.diagnostic.isEmpty()){
            const QString detail=decoded.kind==txt::Kind::EditedBody?
                QStringLiteral("본문이 변경되었습니다. 기존 위치 기반 부분 서식과 문단 서식은 제외하고 기본 서식 및 송출 설정만 적용합니다."):decoded.diagnostic;
            const QString msg=QStringLiteral("원본을 보호하기 위해 다른 이름으로 저장합니다.\n")+detail;
            // Use a consistent, accessible Qt widget on both platforms:
            // macOS native alerts do not reliably expose the window title.
            // Require an explicit affirmative button; close/escape is No.
            QMessageBox review(this);
            review.setOption(QMessageBox::Option::DontUseNativeDialog,true);
            review.setObjectName("txtImportReview");
            review.setWindowTitle(QStringLiteral("TXT 가져오기"));
            review.setIcon(QMessageBox::Question);
            review.setTextFormat(Qt::PlainText);
            review.setText(msg);
            review.setStandardButtons(QMessageBox::Yes|QMessageBox::No);
            review.setDefaultButton(QMessageBox::No);
            review.setEscapeButton(QMessageBox::No);
            if(review.exec()!=QMessageBox::Yes||review.clickedButton()!=review.button(QMessageBox::Yes))return false;
        }
        QString why;
        const bool loaded=loadObserved(observed,decoded,protect,[this]{return confirmLeave();},why);
        if(!loaded&&!why.isEmpty())fileError(why);
        return loaded;
    }
    enum class RecoveryChoice { Restore,Discard,Cancel };
    bool recoveryDestination(const QString &path)const{
        return !recoveryRoot_.isEmpty()&&(sameDestination(recoveryRoot_,path)||path.startsWith(recoveryRoot_+"/",Qt::CaseInsensitive));
    }
    void recoveryMessage(const QString &text,const QString &detail={}){
        recoveryStatus_->setText(text);recoveryStatus_->setToolTip(detail);
    }
    bool clearRecovery(){
        // Explicit lifecycle transitions drain the sole writer before deleting
        // its slot. A late completion can never recreate a cleared checkpoint.
        finishRecovery(true);
        if(!recovery_)return true;
        QString why;
        if(!recovery_->discard(why)){
            recoveryCleanupPending_=true;recoveryMessage(QStringLiteral("복구 정리 실패"),why);return false;
        }
        recoveryCleanupPending_=false;recoveryHasDraft_=false;recoveryHandled_=recoveryRevision_;
        recoveryMessage(QStringLiteral("자동 복구 대기"),QStringLiteral("변경된 대본은 10초 간격으로 별도 저장됩니다."));return true;
    }
    bool attachRecovery(const QString &root,const std::function<RecoveryChoice(const txt::RecoveryRead &)> &choose,QString &why,int interval=10000){
        if(recovery_){why=QStringLiteral("recovery already attached");return false;}
        auto store=std::make_unique<txt::RecoveryStore>(root,storageSchema_);
        if(!store->acquire(why))return false;
        const auto read=store->read();
        bool restored=false;
        if(read.state!=txt::RecoveryState::Missing){
            const auto decision=choose(read);
            if(decision==RecoveryChoice::Cancel){why.clear();return false;}
            if(decision==RecoveryChoice::Discard){if(!store->discard(why))return false;}
            else {
                if(read.state!=txt::RecoveryState::Ready){why=read.diagnostic;return false;}
                const auto decoded=txt::decode(read.draft.nativeBytes,false,txt::TextEncoding::Unicode,storageSchema_);
                if(decoded.kind!=txt::Kind::Native){why=QStringLiteral("invalid recovery payload");return false;}
                if(!installScript(decoded.script,why))return false;
                activeFile_.reset();recoveredDraft_=true;recoveredHint_=read.draft.sourceHint;sourceProtected_=true;
                cleanDigest_.clear();editor_->document()->setModified(true);refreshFileStatus();
                restored=true;
            }
        }
        recoveryHasDraft_=restored;
        recoveryRoot_=QFileInfo(root).canonicalFilePath();recovery_=std::move(store);
        recoveryHandled_=recoveryRevision_;recoveryCleanupPending_=false;
        recoveryMessage(recoveryHasDraft_?QStringLiteral("대본 복구 완료"):QStringLiteral("자동 복구 대기"),
                        QStringLiteral("10초 간격 · 원본과 분리된 복구 데이터"));
        recoveryTimer_.start(interval);why.clear();return true;
    }
    struct RecoveryJobResult {
        quint64 revision=0;
        bool ok=false,hasDraft=false,written=false;
        double encodeMs=0,ioMs=0,workerMs=0;
        QString diagnostic;
    };
    // Only the owner thread touches UI/QTextDocument. Only one recovery
    // writer may be in flight; its store remains alive until joined.
    void finishRecovery(bool wait){
        if(!recoveryJob_.valid())return;
        if(!wait&&recoveryJob_.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
        try{
            const auto result=recoveryJob_.get();
            if(!result.ok){recoveryMessage(QStringLiteral("자동 복구 실패"),result.diagnostic);return;}
            recoveryHasDraft_=result.hasDraft;
            // A newer edit is never acknowledged by an older checkpoint.
            recoveryHandled_=result.revision;
            recoveryEncodeMs_=result.encodeMs;recoveryIoMs_=result.ioMs;recoveryTotalMs_=recoveryCaptureMs_+result.workerMs;
            if(result.written)++recoveryWrites_;
            recoveryMessage(result.hasDraft?QStringLiteral("자동 복구 %1").arg(QTime::currentTime().toString("HH:mm:ss")):QStringLiteral("자동 복구 대기"),
                            QStringLiteral("별도 복구 파일 · 일반 저장 아님"));
        }catch(const std::exception &e){recoveryMessage(QStringLiteral("자동 복구 실패"),QString::fromUtf8(e.what()));}
        catch(...){recoveryMessage(QStringLiteral("자동 복구 실패"),QStringLiteral("unknown recovery worker failure"));}
    }
    bool checkpointRecovery(){
        if(!recovery_)return false;
        finishRecovery(false);
        if(recoveryJob_.valid())return true;
        if(recoveryCleanupPending_){if(!clearRecovery())return false;recoveryHandled_=0;}
        if(recoveryHandled_==recoveryRevision_)return true;
        QElapsedTimer cost;cost.start();
        auto capture=txt::captureDocumentValue(*editor_->document(),currentBaseline(),background_);
        if(!capture.ok()){recoveryMessage(QStringLiteral("자동 복구 실패"),capture.diagnostic);return false;}
        QString hint=activeFile_?activeFile_->path:recoveredHint_;
        if(hint.size()>4096)hint.clear();
        bool unsafeHint=false;for(auto c:hint)if(c.unicode()<32||c.unicode()==127){unsafeHint=true;break;}
        if(unsafeHint)hint.clear();
        const auto revision=recoveryRevision_;const bool modified=editor_->document()->isModified();
        const auto clean=cleanDigest_;const bool hadDraft=recoveryHasDraft_;auto *store=recovery_.get();
        recoveryCaptureMs_=cost.nsecsElapsed()/1e6;
        try{
            recoveryJob_=std::async(std::launch::async,[store,revision,modified,clean,hadDraft,hint,schema=storageSchema_,script=std::move(capture.script)]{
                RecoveryJobResult result;result.revision=revision;QElapsedTimer work;work.start();
                const auto bytes=txt::encode(script,true,schema);
                if(!bytes.ok()){result.diagnostic=bytes.diagnostic;return result;}
                const auto digest=QCryptographicHash::hash(bytes.bytes,QCryptographicHash::Sha256);
                result.encodeMs=work.nsecsElapsed()/1e6;
                QElapsedTimer io;io.start();
                if(!modified&&!clean.isEmpty()&&digest==clean){
                    result.ok=!hadDraft||store->discard(result.diagnostic);
                }else{
                    result.ok=store->checkpoint({bytes.bytes,hint},result.diagnostic);
                    result.hasDraft=result.ok;result.written=result.ok;
                }
                result.ioMs=io.nsecsElapsed()/1e6;result.workerMs=work.nsecsElapsed()/1e6;return result;
            });
        }catch(const std::exception &e){recoveryMessage(QStringLiteral("자동 복구 실패"),QString::fromUtf8(e.what()));return false;}
        return true;
    }
    Qt::CaseSensitivity findSensitivity()const{return findCase_->isChecked()?Qt::CaseSensitive:Qt::CaseInsensitive;}
    QString findNeedle()const{return decodeSearchField(findQuery_->text());}
    QVector<LiteralMatch> currentMatches()const{return findLiteralMatches(*editor_->document(),findNeedle(),findSensitivity(),findIgnoreBreaks_->isChecked());}
    int selectedMatch(const QVector<LiteralMatch> &matches)const{
        const auto cursor=editor_->textCursor();if(!cursor.hasSelection())return -1;
        auto it=std::lower_bound(matches.cbegin(),matches.cend(),cursor.selectionStart(),[](const LiteralMatch &a,int pos){return a.start<pos;});
        if(it==matches.cend()||it->start!=cursor.selectionStart()||it->length!=cursor.selectionEnd()-cursor.selectionStart())return -1;
        return int(it-matches.cbegin());
    }
    void refreshFindResult(){
        if(!findPanel_->isVisible())return;
        if(findNeedle().isEmpty()){findResult_->setText(QStringLiteral("정확한 줄바꿈 \\n · 역슬래시 \\\\"));return;}
        const auto matches=currentMatches();const int index=selectedMatch(matches);
        findResult_->setText(matches.isEmpty()?QStringLiteral("검색 결과 없음"):QStringLiteral("%1 / %2개").arg(index<0?QStringLiteral("—"):QString::number(index+1)).arg(matches.size()));
    }
    void openFind(){
        if(workspaceMode_==2)setWorkspaceMode(0);
        findPanel_->show();findQuery_->setFocus();findQuery_->selectAll();refreshFindResult();
    }
    void navigateFind(bool backwards){
        const auto matches=currentMatches();
        if(matches.isEmpty()){refreshFindResult();return;}
        const auto cursor=editor_->textCursor();
        const int pos=backwards?cursor.selectionStart():cursor.selectionEnd();
        auto it=std::lower_bound(matches.cbegin(),matches.cend(),pos,[](const LiteralMatch &a,int offset){return a.start<offset;});
        if(backwards){if(it==matches.cbegin())it=matches.cend();--it;}
        else if(it==matches.cend())it=matches.cbegin();
        QTextCursor selected(editor_->document());selected.setPosition(it->start);selected.setPosition(it->start+it->length,QTextCursor::KeepAnchor);
        // Don't move the reading anchor during playback. Paused navigation
        // explicitly follows the selected match, even when the find bar has focus.
        editor_->setTextCursor(selected);editor_->ensureCursorVisible();
        followEditor(it->start);refreshDisplay();refreshFindResult();
    }
    void replaceFind(bool all){
        if(findNeedle().isEmpty()){refreshFindResult();return;}
        int only=-1;
        if(!all){const auto matches=currentMatches();const int index=selectedMatch(matches);
            if(index<0){navigateFind(false);return;}only=matches[index].start;
        }
        const int count=replaceLiteralMatches(*editor_->document(),findNeedle(),decodeSearchField(findReplacement_->text()),findSensitivity(),only,findIgnoreBreaks_->isChecked());
        findRefresh_.stop();
        if(count==-2){findResult_->setText(QStringLiteral("변경 취소: 줄바꿈 포함 결과는 \\n을 명시하여 검색한 뒤 바꾸세요."));return;}
        if(count<0){findResult_->setText(QStringLiteral("변경 취소: 최대 10,000건 / 문서 100만 UTF-16 단위"));return;}
        const auto remaining=currentMatches();
        findResult_->setText(QStringLiteral("%1개 변경 · 남은 검색 결과 %2개").arg(count).arg(remaining.size()));
    }
    void setWorkspaceMode(int mode){
        if(mode<0||mode>2)return;
        if(workspaceMode_==0&&mode!=0)splitSizes_=split_->sizes();
        workspaceMode_=mode;
        if(mode==1)previewMeter_->setContext(false,false,0);
        editorPane_->setVisible(mode!=2);previewPane_->setVisible(mode!=1);
        if(mode==0&&splitSizes_.size()==2)split_->setSizes(splitSizes_);
        if(auto *b=viewModes_->button(mode))b->setChecked(true);
        setFocus();
    }
    QScreen *screenForToken(quint64 token)const{
        if(!token)return nullptr;
        for(auto *screen:QGuiApplication::screens())
            if(screen&&!removedScreens_.contains(screen)&&screenTokens_.value(screen)==token)return screen;
        return nullptr;
    }
    static QRect normalOutputRect(QScreen *screen){
        auto area=screen->availableGeometry();if(!area.isValid())area=screen->geometry();
        const int w=std::min(960,std::max(1,area.width()-32));
        const int h=std::min(540,std::max(1,area.height()-80));
        const double scale=std::min(w/960.0,h/540.0);
        const QSize size(std::max(1,int(960*scale)),std::max(1,int(540*scale)));
        return QRect(area.x()+(area.width()-size.width())/2,area.y()+(area.height()-size.height())/2,size.width(),size.height());
    }
    static QRect constrainedOutputRect(const QRect &rect,QScreen *screen){
        auto area=screen->availableGeometry();if(!area.isValid())area=screen->geometry();
        if(!rect.isValid()||!area.isValid())return normalOutputRect(screen);
        const int w=std::min(rect.width(),area.width()),h=std::min(rect.height(),area.height());
        return QRect(std::clamp(rect.x(),area.left(),area.right()-w+1),std::clamp(rect.y(),area.top(),area.bottom()-h+1),w,h);
    }
    void outputMessage(const QString &message){
        outputNotice_->setText(message);outputNotice_->setVisible(!message.isEmpty());
    }
    void releaseOutputPower(){
        if(!powerLease_.release())outputMessage(QStringLiteral("절전 방지 해제 실패 · 프로그램 종료 후 확인하세요"));
    }
    void handlePowerEvent(output::PowerEvent event){
        const bool interrupt=powerState_.observe(event);
        if(!interrupt)return;
        ++powerInterruptEpoch_;
        if(output_&&output_->isVisible()){
            failOutput(QStringLiteral("전원/화면/사용자 세션 변경 · 재생 정지 · 직접 재시작"));
        }
    }
    bool acquireOutputPower(){
        if(!powerWatch_){
            powerWatch_=output::createPowerWatch(quintptr(winId()),[this](output::PowerEvent event){handlePowerEvent(event);});
            if(!powerWatch_){outputMessage(QStringLiteral("전원 상태 감지 초기화 실패 · 송출 시작 취소"));return false;}
        }
        if(powerState_.blocked()){outputMessage(QStringLiteral("절전/잠금/사용자 세션 상태 확인 필요"));return false;}
        // Do not reuse a possibly unreleased prior session's request.
        if(!powerLease_.release()||!powerLease_.acquire()){
            outputMessage(QStringLiteral("절전 방지 요청 실패 · 송출 시작 취소"));return false;
        }
        return true;
    }
    void stopOutputImmediately(){
        cancelSharpOutput();
        if(markerPending())cancelMarkerInput();
        const bool gathered=outputGathered_;
        cancelNativeOutputMode();
        nativeClosePending_=false;pendingGather_.reset();
        if(output_){
            QScopedValueRollback<bool> transition(outputTransition_,true);
            output_->close();
        }
        outputTarget_={};activeScreen_.reset();pendingGatherScreen_.reset();outputFullscreen_=false;outputGathered_=false;
        if(gathered)outputMessage({});
        releaseOutputPower();refreshMonitorLabel();refreshControls();
    }
    void stopOutput(){
#ifdef Q_OS_MACOS
        if(output_&&output_->isVisible()&&(nativeModePending_||nativeFullscreen_||nativeClosePending_)){
            pendingGather_.reset();pendingGatherScreen_.reset();beginNativeOutputClose();return;
        }
#endif
        stopOutputImmediately();
    }
    void toggleOutput(){if(output_&&output_->isVisible())stopOutput();else startOutput();}
    bool nativeTopmost(bool enabled){
        if(!output_||!output_->isVisible())return true;
#ifdef Q_OS_MACOS
        return setMacOutputTopmost(output_.get(),enabled);
#elif defined(Q_OS_WIN)
        const HWND hwnd=reinterpret_cast<HWND>(output_->winId());
        if(!hwnd)return false;
        if(((GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0)==enabled)return true;
        return SetWindowPos(hwnd,enabled?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER)
            &&((GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0)==enabled;
#else
        if(output_->flags().testFlag(Qt::WindowStaysOnTopHint)==enabled)return true;
        output_->setFlag(Qt::WindowStaysOnTopHint,enabled);
        return output_->flags().testFlag(Qt::WindowStaysOnTopHint)==enabled;
#endif
    }
    bool nativeTopmostApplied()const{
        if(!output_||!output_->isVisible())return false;
#ifdef Q_OS_MACOS
        return macOutputTopmost(output_.get());
#elif defined(Q_OS_WIN)
        return (GetWindowLongPtrW(reinterpret_cast<HWND>(output_->winId()),GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
#else
        return output_->flags().testFlag(Qt::WindowStaysOnTopHint);
#endif
    }
    bool applyOutputTopmost(){
        if(!output_||!output_->isVisible())return true;
#ifdef Q_OS_MACOS
        // Native fullscreen owns a separate Space. Apply on return to windowed,
        // never change level during the native transition.
        if(nativeModePending_||nativeFullscreen_||nativeClosePending_)return true;
#endif
        // Avoid native level mutations on the normal OFF path, in particular
        // when completing AppKit fullscreen teardown and gathering a window.
        if(!outputTopmost_&&!nativeTopmostApplied())return true;
        return nativeTopmost(outputTopmost_);
    }
    void setOutputTopmost(bool enabled){
        const bool prior=outputTopmost_;
        outputTopmost_=enabled;
        if(!applyOutputTopmost()){outputTopmost_=prior;outputMessage(QStringLiteral("송출창 항상 위 설정 실패"));}
        refreshControls();
    }
    void failOutput(const QString &message){
        // Hide first: never intentionally continue sending to a fallback
        // monitor. The operator decides whether to start again.
        playback_.pause();pendingFollow_=-1;
        {QScopedValueRollback<bool> guard(outputTransition_,true);if(output_)output_->hide();}
        stopOutputImmediately();++outputFaultCount_;outputMessage(message+(powerLease_.active()?QStringLiteral(" · 절전 방지 해제 실패"):QString()));
    }
    static QString activeChangeMessage(output::ActiveChange change){
        switch(change){
        case output::ActiveChange::Missing:return QStringLiteral("송출 모니터 연결 해제");
        case output::ActiveChange::Identity:return QStringLiteral("송출 모니터 식별 정보 변경");
        case output::ActiveChange::Geometry:return QStringLiteral("송출 모니터 위치/해상도 변경");
        case output::ActiveChange::Scale:return QStringLiteral("송출 모니터 배율 변경");
        case output::ActiveChange::Refresh:return QStringLiteral("송출 모니터 주사율 변경");
        default:return {};
        }
    }
    void validateOutputTarget(){
        if(outputTransition_||!output_||!output_->isVisible())return;
        const auto resolved=output::resolve(screenInventory_,outputTarget_);
        auto *screen=resolved.ready()?screenForToken(resolved.token):nullptr;
        if(!screen||output_->screen()!=screen||!activeScreen_){
            failOutput(QStringLiteral("송출 대상 변경 · 재생 정지 · 직접 재시작"));return;
        }
        const auto change=output::activeChange(*activeScreen_,screenInventory_);
        if(change!=output::ActiveChange::Stable){
            failOutput(activeChangeMessage(change)+QStringLiteral(" · 재생 정지 · 직접 재시작"));return;
        }
        if(pendingGatherScreen_&&output::activeChange(*pendingGatherScreen_,screenInventory_)!=output::ActiveChange::Stable)
            failOutput(QStringLiteral("모으기 대상 변경 · 재생 정지 · 직접 재시작"));
    }
    bool startOutput(){
        if(nativeClosePending_)return false;
        if(output_&&output_->isVisible())return true;
        refreshScreenInventory();
        if(!monitorResolution_.ready()){
            outputMessage(QStringLiteral("모니터를 다시 선택하세요"));return false;
        }
        auto *screen=screenForToken(monitorResolution_.token);
        const auto it=std::find_if(screenInventory_.cbegin(),screenInventory_.cend(),[&](const auto &s){return s.token==monitorResolution_.token;});
        if(!screen||it==screenInventory_.cend()){
            outputMessage(QStringLiteral("송출 대상 연결 확인 필요"));return false;
        }
        return createOutputSession(output::choose(*it),!isolatedRun()&&screenInventory_.size()>1,false);
    }
    bool createOutputSession(const output::Selection &pinned,bool fullscreen,bool gathered){
        if(output_&&output_->isVisible())return false;
        const auto resolved=output::resolve(screenInventory_,pinned);
        auto *screen=resolved.ready()?screenForToken(resolved.token):nullptr;
        const auto info=std::find_if(screenInventory_.cbegin(),screenInventory_.cend(),[&](const auto &s){return s.token==resolved.token;});
        if(!screen||info==screenInventory_.cend()){outputMessage(QStringLiteral("송출 대상 연결 확인 필요"));return false;}
        const auto contract=*info;
        if(!acquireOutputPower()){playback_.pause();return false;}
        const auto powerEpoch=powerInterruptEpoch_;
        {
            QScopedValueRollback<bool> transition(outputTransition_,true);
            if(output_)QObject::disconnect(output_.get(),nullptr,this,nullptr);
            cancelSharpOutput();outSurface_=nullptr;output_.reset();outputMeter_=std::make_shared<FrameMeter>();
            ++outputSession_;outputTarget_=pinned;activeScreen_=contract;outputGathered_=gathered;pendingGatherScreen_.reset();
            cancelNativeOutputMode();nativeModeCompletions_=0;
            output_=std::make_unique<QQuickWindow>();output_->setTitle(QStringLiteral("Studio Prompter — 송출 개발용"));
            output_->setColor(Qt::black);output_->setCursor(QCursor(Qt::BlankCursor));
            // Assign screen before native creation, then set logical bounds;
            // setScreen alone does not reposition a window on a shared desktop.
            output_->setScreen(screen);normalOutputBounds_=normalOutputRect(screen);
            output_->setGeometry(normalOutputBounds_);
            outSurface_=makeSurface(output_.get());outSurface_->setHideMarkers(!showOutputMarkers_);attachMeter(output_.get(),outSurface_,outputMeter_);
            if(displaySnapshot_)outSurface_->setSnapshot(displaySnapshot_);
            options();outSurface_->setPosition(displayPosition_);
            connect(output_.get(),&QWindow::screenChanged,this,[this](QScreen *){validateOutputTarget();});
            const auto renderSession=outputSession_;
            connect(output_.get(),&QQuickWindow::sceneGraphError,this,[this,renderSession](QQuickWindow::SceneGraphError,const QString &){
                // The signal may originate on the render thread. Never close
                // a window from it or let an old session stop a new output.
                if(renderSession==outputSession_&&output_&&output_->isVisible())
                    failOutput(QStringLiteral("송출 렌더링 오류 · 재생 정지 · 직접 재시작"));
            },Qt::QueuedConnection);
            connect(output_.get(),&QWindow::visibleChanged,this,[this](bool visible){
                if(!visible&&!outputTransition_){
                    if(outputGathered_)outputMessage({});
                    cancelNativeOutputMode();nativeClosePending_=false;pendingGather_.reset();activeScreen_.reset();pendingGatherScreen_.reset();outputTarget_={};outputFullscreen_=false;outputGathered_=false;
                    releaseOutputPower();refreshMonitorLabel();refreshControls();
                }
            });
            outputFullscreen_=fullscreen;
#ifdef Q_OS_MACOS
            // Observe AppKit completion, not Qt's eagerly updated requested state.
            const auto session=outputSession_;
            if(!observeMacFullscreen(output_.get(),[this,session](bool full,bool completed){
                if(session!=outputSession_||!output_||!output_->isVisible())return;
                if(!completed){
                    if(!nativeModePending_){
                        if(full)normalOutputBounds_=output_->geometry();
                        outputFullscreen_=full;beginNativeOutputMode();
                    }
                    return;
                }
                const auto serial=nativeModeSerial_;
                // Leave AppKit/Qt's notification stack before changing geometry
                // or issuing another native transition.
                QTimer::singleShot(0,this,[this,session,serial,full]{
                    if(session==outputSession_&&serial==nativeModeSerial_)
                        finishNativeOutputMode(full);
                });
            })){
                cancelNativeOutputMode();outputFullscreen_=false;outputTarget_={};activeScreen_.reset();outputGathered_=false;
                outputMessage(QStringLiteral("송출창 전체화면 상태 확인 실패"));releaseOutputPower();return false;
            }
            if(fullscreen){beginNativeOutputMode();output_->showFullScreen();}
            else output_->show();
#else
            if(outputFullscreen_){output_->setGeometry(screen->geometry());output_->showFullScreen();}
            else output_->show();
#endif
        }
        if(powerEpoch!=powerInterruptEpoch_||powerState_.blocked()){
            failOutput(QStringLiteral("송출 시작 중 전원 상태 변경 · 재생 정지"));return false;
        }
        if(!output_||!output_->isVisible()){releaseOutputPower();return false;}
        outputMessage(gathered?QStringLiteral("운영 화면으로 모음"):QString{});validateOutputTarget();
        if(!applyOutputTopmost())outputMessage(QStringLiteral("송출창 항상 위 설정 실패"));
        refreshMonitorLabel();refreshControls();return output_&&output_->isVisible();
    }
    bool gatherOutput(){
        if(!output_||!output_->isVisible()||outputTransition_||nativeClosePending_)return false;
        refreshScreenInventory();
        if(!output_->isVisible())return false;
        auto *operatorScreen=windowHandle()?windowHandle()->screen():nullptr;
        const auto token=operatorScreen?screenTokens_.value(operatorScreen):0;
        const auto it=std::find_if(screenInventory_.cbegin(),screenInventory_.cend(),[&](const auto &s){return s.token==token;});
        if(!token||it==screenInventory_.cend()){
            outputMessage(QStringLiteral("운영 화면 확인 필요"));return false;
        }
        const auto pinned=output::choose(*it);
        // Explicit user action, not a hotplug fallback. Close the old output
        // before a fresh window is created; never maintain two live outputs.
        // This avoids relying on asynchronous native fullscreen migration.
#ifdef Q_OS_MACOS
        if(nativeModePending_||nativeFullscreen_){
            pendingGather_=pinned;pendingGatherScreen_=*it;beginNativeOutputClose();return true;
        }
#endif
        stopOutputImmediately();
        if(!createOutputSession(pinned,false,true)){
            failOutput(QStringLiteral("송출창 모으기 실패 · 재생 정지"));return false;
        }
        return true;
    }
    // Keep cancellation scoped to the session; stale completions/timeouts
    // may never reopen or manipulate a subsequently created output window.
    void cancelNativeOutputMode(){
        ++nativeModeSerial_;nativeModePending_=false;nativeFullscreen_=false;
    }
    bool outputModeSettled(bool full)const{
#ifdef Q_OS_MACOS
        return !nativeModePending_&&nativeFullscreen_==full;
#else
        Q_UNUSED(full);return true;
#endif
    }
#ifdef Q_OS_MACOS
    void beginNativeOutputClose(){
        if(nativeClosePending_)return;
        nativeClosePending_=true;outputFullscreen_=false;
        // Remove all visible script content immediately, but keep the native
        // window alive until AppKit has completed exiting its fullscreen Space.
        output_->setOpacity(0.0);
        requestNativeOutputMode();refreshControls();
    }
    void beginNativeOutputMode(){
        nativeModePending_=true;
        const auto serial=++nativeModeSerial_,session=outputSession_;
        QTimer::singleShot(12000,output_.get(),[this,serial,session]{
            if(session==outputSession_&&serial==nativeModeSerial_&&nativeModePending_
                &&output_&&output_->isVisible()){
                failOutput(QStringLiteral("전체화면 전환 확인 실패 · 재생 정지"));
            }
        });
    }
    void requestNativeOutputMode(){
        if(!output_||!output_->isVisible()||nativeModePending_||outputFullscreen_==nativeFullscreen_)return;
        validateOutputTarget();if(!output_->isVisible())return;
        if(outputFullscreen_){normalOutputBounds_=output_->geometry();if(outputTopmost_)nativeTopmost(false);}
        beginNativeOutputMode();
        if(outputFullscreen_)output_->showFullScreen();
        else output_->showNormal();
    }
    void finishNativeOutputMode(bool full){
        if(!output_||!output_->isVisible()||!nativeModePending_)return;
        nativeModePending_=false;nativeFullscreen_=full;++nativeModeCompletions_;
        validateOutputTarget();if(!output_->isVisible())return;
        if(nativeClosePending_){
            if(full){requestNativeOutputMode();return;}
            const auto gather=pendingGather_;
            stopOutputImmediately();
            // Only an explicit, still-valid Gather request may create a new
            // window. Failure, cancellation or timeout never restarts output.
            if(gather&&!createOutputSession(*gather,false,true))
                failOutput(QStringLiteral("송출창 모으기 실패 · 재생 정지"));
            return;
        }
        auto *screen=screenForToken(outputTarget_.token);if(!screen)return;
        // Never resize an NSWindow while its fullscreen animation is active.
        if(!full)output_->setGeometry(constrainedOutputRect(normalOutputBounds_,screen));
        validateOutputTarget();if(!output_->isVisible())return;
        requestNativeOutputMode();if(!applyOutputTopmost())outputMessage(QStringLiteral("송출창 항상 위 설정 실패"));refreshControls();
    }
#endif
    bool toggleOutputFullscreen(){
        if(!output_||!output_->isVisible()||nativeClosePending_)return false;
        validateOutputTarget();if(!output_->isVisible())return false;
        auto *screen=screenForToken(outputTarget_.token);if(!screen)return false;
#ifdef Q_OS_MACOS
        // A second command during animation records the latest intent;
        // do not send another Cocoa toggle until DidEnter/DidExit.
        outputFullscreen_=!outputFullscreen_;requestNativeOutputMode();
#else
        {
            QScopedValueRollback<bool> transition(outputTransition_,true);
            if(!outputFullscreen_){
                normalOutputBounds_=output_->geometry();outputFullscreen_=true;
                output_->setGeometry(screen->geometry());output_->showFullScreen();
            }else{
                outputFullscreen_=false;output_->showNormal();
                output_->setGeometry(constrainedOutputRect(normalOutputBounds_,screen));
            }
        }
#endif
        validateOutputTarget();if(!applyOutputTopmost())outputMessage(QStringLiteral("송출창 항상 위 설정 실패"));refreshControls();return output_->isVisible();
    }
    static bool isolatedRun(){
        const auto args=QCoreApplication::arguments();
        return args.contains("--integration")||args.contains("--smoke")||args.contains("--recovery-probe")||args.contains("--ui-dpi-probe");
    }
    static output::Selection readMonitorChoice(QSettings &settings){
        return output::deserialize(settings.value("OutputMonitorV1/preference","auto").toString());
    }
    static bool writeMonitorChoice(QSettings &settings,const output::Selection &choice){
        settings.setValue("OutputMonitorV1/preference",output::serialize(choice));settings.sync();
        return settings.status()==QSettings::NoError;
    }
    void initializeScreenInventory(){
        if(!isolatedRun()){QSettings settings;monitorChoice_=readMonitorChoice(settings);}
        connect(qApp,&QGuiApplication::screenAdded,this,[this](QScreen *screen){removedScreens_.remove(screen);refreshScreenInventory();});
        connect(qApp,&QGuiApplication::screenRemoved,this,[this](QScreen *screen){
            removedScreens_.insert(screen);screenTokens_.remove(screen);
            QObject::disconnect(screen,nullptr,this,nullptr);
            refreshScreenInventory();
        });
        connect(qApp,&QGuiApplication::primaryScreenChanged,this,[this](QScreen *){refreshScreenInventory();});
        refreshScreenInventory();
    }
    void refreshScreenInventory(){
        QVector<output::ScreenInfo> inventory;QSet<QScreen*> live;
        for(auto *screen:QGuiApplication::screens()){
            if(!screen||removedScreens_.contains(screen))continue;
            live.insert(screen);
            if(!screenTokens_.contains(screen)){
                screenTokens_.insert(screen,++nextScreenToken_);
                const auto changed=[this]{refreshScreenInventory();};
                connect(screen,&QScreen::geometryChanged,this,changed);
                connect(screen,&QScreen::availableGeometryChanged,this,changed);
                connect(screen,&QScreen::logicalDotsPerInchChanged,this,changed);
                connect(screen,&QScreen::physicalDotsPerInchChanged,this,changed);
                connect(screen,&QScreen::refreshRateChanged,this,changed);
            }
            output::ScreenInfo info;
            info.token=screenTokens_.value(screen);info.name=screen->name();info.manufacturer=screen->manufacturer();
            info.model=screen->model();info.serial=screen->serialNumber();
            info.geometry=screen->geometry();info.availableGeometry=screen->availableGeometry();
            info.scale=screen->devicePixelRatio();info.refreshHz=screen->refreshRate();
            info.primary=screen==QGuiApplication::primaryScreen();inventory.append(info);
        }
        for(auto it=screenTokens_.begin();it!=screenTokens_.end();){
            if(!live.contains(it.key()))it=screenTokens_.erase(it);else ++it;
        }
        screenInventory_=output::orderedScreens(inventory);
        monitorResolution_=output::resolve(screenInventory_,monitorChoice_);
        if(!monitorChoice_.automatic&&!monitorChoice_.token){
            // A successful persisted strong match is pinned to this live
            // session. Missing/ambiguous/weak matches require explicit choice
            // even if a matching monitor later appears.
            if(monitorResolution_.ready())monitorChoice_.token=monitorResolution_.token;
            else monitorChoice_.requireConfirmation=true;
        }
        validateOutputTarget();
        refreshMonitorLabel();
    }
    QString monitorDescription()const{
        for(int i=0;i<screenInventory_.size();++i)if(monitorResolution_.ready()&&screenInventory_[i].token==monitorResolution_.token)
            return (monitorChoice_.automatic?QStringLiteral("자동 선택 · "):QStringLiteral("직접 선택 · "))+output::label(screenInventory_[i],i+1);
        switch(monitorResolution_.state){
        case output::SelectionState::NoScreen:return QStringLiteral("사용 가능한 모니터 없음");
        case output::SelectionState::Missing:return QStringLiteral("선택한 모니터 연결 해제 · 다시 선택하세요");
        case output::SelectionState::Ambiguous:return QStringLiteral("모니터 식별 정보 중복 · 다시 선택하세요");
        case output::SelectionState::Confirm:return QStringLiteral("이전 모니터 확인 필요 · 다시 선택하세요");
        default:return QStringLiteral("모니터 선택 필요");
        }
    }
    void refreshMonitorLabel(){
        if(!monitorButton_)return;
        QString text=QStringLiteral("모니터 확인"),detail=monitorDescription();
        const bool active=output_&&output_->isVisible();
        const auto shown=active?output::resolve(screenInventory_,outputTarget_):monitorResolution_;
        for(int i=0;i<screenInventory_.size();++i)if(shown.ready()&&screenInventory_[i].token==shown.token){
            text=(active?(outputGathered_?QStringLiteral("모음 · "):QStringLiteral("송출 · ")):(monitorChoice_.automatic?QStringLiteral("자동 · "):QStringLiteral("선택 · ")))+QString::number(i+1)+QStringLiteral("번");
            if(active)detail=QStringLiteral("현재 송출 · ")+output::label(screenInventory_[i],i+1)+QStringLiteral("\n다음 송출 대상: ")+monitorDescription();
            break;
        }
        monitorButton_->setText(text);
        monitorButton_->setToolTip(detail+QStringLiteral("\n송출 시작 시 적용 · 변경하려면 송출을 종료하세요."));
        monitorButton_->setAccessibleName(QStringLiteral("송출 대상 모니터 · ")+text);
    }
    bool selectMonitor(quint64 token){
        if(output_&&output_->isVisible())return false;
        refreshScreenInventory();
        output::Selection next;
        if(token){
            const auto it=std::find_if(screenInventory_.cbegin(),screenInventory_.cend(),[&](const auto &s){return s.token==token;});
            if(it==screenInventory_.cend())return false;
            next=output::choose(*it);
            if(!output::resolve(screenInventory_,next).ready())return false;
        }
        monitorChoice_=next;refreshScreenInventory();
        if(!isolatedRun()){
            QSettings settings;
            if(!writeMonitorChoice(settings,monitorChoice_))monitorButton_->setToolTip(monitorDescription()+QStringLiteral("\n선택 기억 실패 · 현재 실행 중에만 유지됩니다."));
        }
        return true;
    }
    void showMonitorMenu(){
        if(output_&&output_->isVisible())return;
        refreshScreenInventory();
        QMenu menu(this);menu.setToolTipsVisible(true);
        auto *automatic=menu.addAction(QStringLiteral("자동 선택 (보조 모니터 우선)"));automatic->setCheckable(true);automatic->setChecked(monitorChoice_.automatic);
        automatic->setData(QVariant::fromValue<qulonglong>(0));menu.addSeparator();
        for(int i=0;i<screenInventory_.size();++i){
            const auto &screen=screenInventory_[i];
            QString name=output::label(screen,i+1);name.replace("&","&&");
            auto *action=menu.addAction(name);action->setCheckable(true);
            action->setChecked(!monitorChoice_.automatic&&monitorResolution_.ready()&&monitorResolution_.token==screen.token);
            action->setData(QVariant::fromValue<qulonglong>(screen.token));
        }
        menu.addSeparator();auto *notice=menu.addAction(QStringLiteral("송출 시작 시 선택한 화면에 배치합니다."));notice->setEnabled(false);
        if(auto *action=menu.exec(monitorButton_->mapToGlobal(QPoint(0,monitorButton_->height())))){
            if(action->data().isValid()&&!selectMonitor(action->data().toULongLong()))
                QMessageBox::warning(this,QStringLiteral("모니터 선택 실패"),QStringLiteral("모니터 연결 상태가 변경되었습니다. 다시 선택하세요."));
        }
    }
    std::optional<QSize> selectedMonitorRatio(){
        refreshScreenInventory();
        if(!monitorResolution_.ready())return {};
        auto *screen=screenForToken(monitorResolution_.token);
        if(!screen)return {};
        const QSize size=screen->geometry().size();
        if(!output::Geometry::heightForRatio(size.width(),size.height()))return {};
        return size;
    }
    static QString presetPlatform(){
#ifdef Q_OS_MACOS
        return QStringLiteral("macos");
#elif defined(Q_OS_WIN)
        return QStringLiteral("windows");
#else
        return QStringLiteral("other");
#endif
    }
    // Capture only global choices, never the cursor's local style, text,
    // positional runs, file identity or current playback position/mode.
    bool capturePreset(preset::Value &out,QString &why)const{
        if(storageSchema_!=txt::OutputSchema::Geometry){why=QStringLiteral("현재 출력 설정 형식을 지원하지 않습니다.");return false;}
        if(playback_.speed()<0){why=QStringLiteral("역재생 속도는 프리셋에 저장할 수 없습니다. 정방향 속도를 지정하세요.");return false;}
        const auto keyError=allKeyError(operatorKeys_,lineKeys_,editKeys_);
        if(!keyError.isEmpty()){why=keyError;return false;}
        preset::Value v;v.settings=currentBaseline().settings;
        v.environment.speed=int(playback_.speed());
        v.environment.zoom=editorView_->percent();v.environment.follow=followEditorToggle_->isChecked();
        v.environment.mirrorX=mirror_;v.environment.mirrorY=mirrorY_;v.environment.enter=enter_;v.environment.showMarkers=showOutputMarkers_;
        v.localShortcuts={{"platform",presetPlatform()},
            {"operator",QJsonArray::fromStringList(encodeOperatorKeys(operatorKeys_,lineKeys_))},
            {"edit",QJsonArray::fromStringList(encodeEditKeys(editKeys_))}};
        if(!v.valid()){why=QStringLiteral("지원하지 않는 환경설정입니다. 기존 프리셋은 변경하지 않습니다.");return false;}
        out=std::move(v);why.clear();return true;
    }
    QString presetCatalogPath()const{
        if(isolatedRun())return presetPathOverride_; // explicit integration sandbox only
        const auto base=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if(base.isEmpty())return {};
        const auto folder=QDir(base).filePath("presets-v1");
        if(QFileInfo(folder).isSymLink()||!QDir().mkpath(folder)||QFileInfo(folder).isSymLink())return {};
        return QDir(folder).filePath("catalog.json");
    }
    bool presetApplyAllowed()const{
        return storageSchema_==txt::OutputSchema::Geometry&&playback_.mode()==Playback::Mode::Paused&&
            (!output_||!output_->isVisible())&&!nativeClosePending_&&!nativeModePending_&&!outputTransition_;
    }
    // Persist the existing device-local preference keys together. No new
    // format, no unrelated QSettings changes. Roll back values on sync error.
    static bool writePresetPreferences(QSettings &cfg,const OperatorKeys &ops,const LineKeys &lines,const EditKeys &edit,std::optional<bool> markers={}){
        if(!allKeyError(ops,lines,edit).isEmpty()||!cfg.isWritable()||cfg.status()!=QSettings::NoError)return false;
        QStringList names{"OperatorKeysV1/table","EditKeysV1/table"};
        QList<QVariant> values{QVariant(encodeOperatorKeys(ops,lines)),QVariant(encodeEditKeys(edit))};
        if(markers.has_value()){names.append("OutputMarkersV1/visibility");values.append(QVariant(*markers?QStringLiteral("show"):QStringLiteral("hide")));}
        QList<QVariant> before;QList<bool> existed;
        for(const auto &key:names){existed.append(cfg.contains(key));before.append(cfg.value(key));}
        for(int i=0;i<names.size();++i)cfg.setValue(names[i],values[i]);
        cfg.sync();if(cfg.status()==QSettings::NoError)return true;
        for(int i=0;i<names.size();++i){if(existed[i])cfg.setValue(names[i],before[i]);else cfg.remove(names[i]);}
        cfg.sync();return false;
    }
    preset::Value factoryPreset()const{
        preset::Value v;
        v.localShortcuts={{"platform",presetPlatform()},
            {"operator",QJsonArray::fromStringList(encodeOperatorKeys(OperatorKeys{},LineKeys{}))},
            {"edit",QJsonArray::fromStringList(encodeEditKeys(EditKeys{}))}};
        return v;
    }
    bool applyPresetValue(const preset::Value &v,QString &why,bool startup=false){
        why.clear();
        if(!presetApplyAllowed()){why=QStringLiteral("재생을 정지하고 송출창을 닫은 후 적용하세요.");return false;}
        if(!v.valid()){why=QStringLiteral("잘못된 프리셋 설정입니다.");return false;}
        if(startup&&(activeFile_||recovery_||dirtyCurrent())){why=QStringLiteral("시작 기본값은 초기 대본에만 적용할 수 있습니다.");return false;}
        OperatorKeys ops=operatorKeys_;LineKeys lines=lineKeys_;EditKeys edit=editKeys_;
        // Absent or foreign tables are not portable: retain local bindings.
        if(!v.localShortcuts.isEmpty()&&v.localShortcuts.value("platform").toString()==presetPlatform()){
            const auto strings=[](const QJsonValue &j){QStringList list;for(const auto &item:j.toArray())list.append(item.toString());return list;};
            const auto opValues=strings(v.localShortcuts.value("operator")),editValues=strings(v.localShortcuts.value("edit"));
            if(!decodeOperatorKeys(opValues,ops,lines)||!decodeEditKeysWithPinMigration(editValues,ops,lines,edit,opValues.size()==13)){
                why=QStringLiteral("프리셋 단축키가 잘못되었거나 충돌합니다. 현재 설정을 유지합니다.");return false;
            }
        }
        if(!allKeyError(ops,lines,edit).isEmpty()){why=QStringLiteral("단축키 충돌을 먼저 해결하세요.");return false;}
        const bool documentChanged=currentBaseline().settings!=v.settings;
        txt::StagedDocument staged;
        if(documentChanged){
            staged=txt::stageRebasedSettings(*editor_->document(),currentBaseline(),background_,v.settings,storageSchema_);
            if(!staged.ok()||!staged.geometry){why=QStringLiteral("대본 서식 검증 실패: ")+staged.diagnostic;return false;}
        }
        // Startup defaults are session choices; ordinary apply/reset persists
        // the same key/marker preferences as their individual settings pages.
        std::unique_ptr<QSettings> cfg;
        if(!startup){
            if(!isolatedRun())cfg=std::make_unique<QSettings>();
            else if(!presetSettingsOverride_.isEmpty())cfg=std::make_unique<QSettings>(presetSettingsOverride_,QSettings::IniFormat);
        }
        if(cfg&&!writePresetPreferences(*cfg,ops,lines,edit,v.environment.showMarkers)){
            why=QStringLiteral("단축키 또는 마커 설정 저장 실패. 현재 대본을 변경하지 않습니다.");return false;
        }
        QScopedValueRollback<bool> guard(syncing_,true);
        const auto cursor=editor_->textCursor();
        const int anchor=cursor.anchor(),position=cursor.position();
        pendingFollow_=-1;cancelMarkerInput();
        if(documentChanged){
            auto &doc=*editor_->document();
            const auto oldGeometry=outputGeometry_;
            const auto oldBackground=background_;
            QTextCursor transaction(&doc);transaction.beginEditBlock();
            if(!applyStagedFormatting(doc,*staged.document)){
                transaction.endEditBlock();
                if(cfg)writePresetPreferences(*cfg,operatorKeys_,lineKeys_,editKeys_,showOutputMarkers_);
                why=QStringLiteral("대본 구조가 변경되어 적용할 수 없습니다.");return false;
            }
            // Use the outer native undo block for document-wide paint and
            // geometry, without starting layout against an intermediate doc.
            if(!oldGeometry||oldGeometry->json()!=staged.geometry->json()){
                outputGeometry_=staged.geometry;syncGeometryLead();options();
                if(doc.isUndoRedoEnabled())doc.appendUndoItem(new GeometryUndo([this](std::optional<output::Geometry> value){
                    outputGeometry_=std::move(value);syncGeometryLead();options();visualHistorySignal_=false;
                },oldGeometry,staged.geometry));
            }
            if(oldBackground!=staged.background){
                applyPromptBackground(staged.background);
                if(doc.isUndoRedoEnabled())doc.appendUndoItem(new BackgroundUndo([this](QColor value){
                    applyPromptBackground(value);visualHistorySignal_=false;
                },oldBackground,staged.background));
            }
            visualHistorySignal_=false;transaction.endEditBlock();
            QTextCursor restored(&doc);restored.setPosition(anchor);restored.setPosition(position,QTextCursor::KeepAnchor);editor_->setTextCursor(restored);
            // Retain the logical reading position via the existing generation
            // remap; never seek to the selection or reset the playback clock.
            pendingFollow_=-1;invalidateLayout();startLayout();
        }
        playback_.stopReverse();playback_.pause();playback_.setSpeed(v.environment.speed);playback_.pause();
        operatorKeys_=ops;lineKeys_=lines;editKeys_=edit;updateKeyHint();updateEditKeys();
        auto *zoom=findChild<QComboBox*>("editorZoom");
        {const QSignalBlocker block(zoom);int index=zoom->findData(v.environment.zoom);
         if(index<0){zoom->addItem(QString::number(v.environment.zoom)+"%",v.environment.zoom);index=zoom->count()-1;}
         zoom->setCurrentIndex(index);editorView_->setPercent(v.environment.zoom);}
        followEditorToggle_->setChecked(v.environment.follow);
        findChild<QCheckBox*>("enter")->setChecked(v.environment.enter);
        findChild<QCheckBox*>("mirror")->setChecked(v.environment.mirrorX);
        findChild<QCheckBox*>("mirrorY")->setChecked(v.environment.mirrorY);
        applyMarkerVisibility(v.environment.showMarkers);options();
        refreshToolbar();refreshControls();refreshFileStatus();
        if(startup){editor_->document()->clearUndoRedoStacks();markFileClean();}
        return true;
    }
    bool applyStartupPreset(QString &why){
        why.clear();const auto path=presetCatalogPath();
        if(path.isEmpty()){why=QStringLiteral("프리셋 저장 경로를 확인할 수 없습니다.");return false;}
        const auto observed=preset::readCatalog(path);
        if(!observed.ok()){why=observed.diagnostic;return false;}
        if(observed.catalog.defaultName.isEmpty())return true;
        const int index=observed.catalog.indexOf(observed.catalog.defaultName);
        if(index<0){why=QStringLiteral("기본 프리셋을 찾을 수 없습니다.");return false;}
        return applyPresetValue(observed.catalog.entries[index].value,why,true);
    }
    QString choosePresetFile(QWidget *parent,bool exporting)const{
        // Integration drives the actual manager buttons and review dialog,
        // with isolated destinations in place of the platform file picker.
        if(isolatedRun())return exporting?presetExportOverride_:presetImportOverride_;
        if(exporting)return QFileDialog::getSaveFileName(parent,QStringLiteral("프리셋 TXT 내보내기"),
            QStringLiteral("Studio-Prompter-Preset.txt"),QStringLiteral("프리셋 TXT (*.txt)"),nullptr,QFileDialog::DontConfirmOverwrite);
        return QFileDialog::getOpenFileName(parent,QStringLiteral("프리셋 파일 가져오기"),QString(),
            QStringLiteral("프리셋 파일 (*.txt *.json);;프리셋 TXT (*.txt);;기존 JSON (*.json)"));
    }
    bool exportPresetFile(QString path,const preset::Entry &entry,QString &why)const{
        why.clear();
        if(path.isEmpty()){why=QStringLiteral("저장 경로가 없습니다.");return false;}
        if(!path.endsWith(".txt",Qt::CaseInsensitive))path+=QStringLiteral(".txt");
        const auto encoded=preset::encodePortable(entry);
        if(!encoded.ok()){why=encoded.diagnostic;return false;}
        const auto dest=txt::readFile(path);
        if(dest.stamp.state!=txt::FileState::Missing){
            why=QStringLiteral("기존 파일 또는 읽을 수 없는 경로에는 저장하지 않습니다. 새 파일 이름을 선택하세요.");return false;
        }
        const auto catalogPath=presetCatalogPath();
        const auto catalogDir=QFileInfo(catalogPath).absolutePath();
        if(historyDestination(dest.stamp.path)||recoveryDestination(dest.stamp.path)||sameDestination(recoveredHint_,dest.stamp.path)||
            (activeFile_&&sameDestination(activeFile_->path,dest.stamp.path))||
            (!catalogPath.isEmpty()&&(sameDestination(catalogPath,dest.stamp.path)||
             (!isolatedRun()&&dest.stamp.path.startsWith(catalogDir+"/",Qt::CaseInsensitive))))){
            why=QStringLiteral("대본 원본이나 프로그램 내부 저장소에는 내보낼 수 없습니다.");return false;
        }
        const auto written=txt::writeFileAtomic(dest.stamp,encoded.bytes);
        if(!written.ok()){why=written.diagnostic;return false;}
        return true;
    }
    QWidget *createPresetPanel(QDialog *dialog,std::function<void()> onApplied){
        auto *panel=new QWidget(dialog);panel->setObjectName("presetPanel");
        auto *layout=new QVBoxLayout(panel);layout->setContentsMargins(0,0,0,0);
        auto *info=new QLabel(QStringLiteral("현재 전체 서식 및 환경설정과 이 OS의 단축키를 저장합니다. 대본 내용과 개별 선택 서식은 저장하지 않습니다."));
        info->setWordWrap(true);layout->addWidget(info);
        auto *list=new QComboBox;list->setObjectName("presetList");list->setEditable(false);layout->addWidget(list);
        auto *status=new QLabel;status->setObjectName("presetStatus");status->setTextFormat(Qt::PlainText);status->setWordWrap(true);layout->addWidget(status);
        auto *save=new QPushButton(QStringLiteral("현재 설정 새로 저장"));save->setObjectName("presetSave");
        auto *overwrite=new QPushButton(QStringLiteral("선택 프리셋 덮어쓰기"));overwrite->setObjectName("presetOverwrite");
        auto *rename=new QPushButton(QStringLiteral("이름 변경"));rename->setObjectName("presetRename");
        auto *duplicate=new QPushButton(QStringLiteral("복제"));duplicate->setObjectName("presetDuplicate");
        auto *remove=new QPushButton(QStringLiteral("삭제"));remove->setObjectName("presetDelete");
        auto *makeDefault=new QPushButton(QStringLiteral("시작 기본값 지정"));makeDefault->setObjectName("presetDefault");
        auto *clearDefault=new QPushButton(QStringLiteral("기본값 지정 해제"));clearDefault->setObjectName("presetClearDefault");
        auto *reload=new QPushButton(QStringLiteral("목록 새로고침"));reload->setObjectName("presetReload");
        auto *apply=new QPushButton(QStringLiteral("선택 프리셋 적용"));apply->setObjectName("presetApply");
        auto *reset=new QPushButton(QStringLiteral("공장 초기화 (현재 설정)"));reset->setObjectName("presetFactoryReset");
        auto *importFile=new QPushButton(QStringLiteral("프리셋 파일 가져오기 (TXT / 기존 JSON)"));importFile->setObjectName("presetImport");
        auto *exportFile=new QPushButton(QStringLiteral("선택 프리셋 TXT 내보내기"));exportFile->setObjectName("presetExport");
        auto *grid=new QGridLayout;layout->addLayout(grid);int row=0;
        for(auto *button:{apply,save,overwrite,rename,duplicate,remove,makeDefault,clearDefault,importFile,exportFile,reset,reload}){grid->addWidget(button,row/2,row%2);++row;}
        auto *note=new QLabel(QStringLiteral("적용·초기화는 정지 및 송출 종료 상태에서만 가능합니다. 대본 및 개별 강조 서식은 유지됩니다. 초기화는 저장된 프리셋과 시작 기본 지정은 보존합니다. 다음 시작에도 초기값을 원하면 기본값 지정을 해제하세요."));
        note->setWordWrap(true);layout->addWidget(note);
        const auto path=presetCatalogPath();
        auto observed=std::make_shared<decltype(preset::readCatalog(path))>(preset::readCatalog(path));
        const auto selected=[=](){return list->currentData().toString();};
        const auto enable=[=](){
            const bool ok=!path.isEmpty()&&observed->ok();
            const bool has=ok&&observed->catalog.indexOf(selected())>=0;
            save->setEnabled(ok&&observed->catalog.entries.size()<preset::MaxPresets);
            overwrite->setEnabled(has);rename->setEnabled(has);remove->setEnabled(has);makeDefault->setEnabled(has);
            duplicate->setEnabled(has&&observed->catalog.entries.size()<preset::MaxPresets);
            clearDefault->setEnabled(ok&&!observed->catalog.defaultName.isEmpty());
            reload->setEnabled(!path.isEmpty());
            apply->setEnabled(has&&presetApplyAllowed());
            reset->setEnabled(presetApplyAllowed());
            importFile->setEnabled(ok&&observed->catalog.entries.size()<preset::MaxPresets);
            exportFile->setEnabled(has);
        };
        const auto refresh=[=](const QString &prefer){
            const QSignalBlocker guard(list);list->clear();
            if(!path.isEmpty()&&observed->ok()){
                for(const auto &entry:observed->catalog.entries)
                    list->addItem(entry.name==observed->catalog.defaultName?entry.name+QStringLiteral(" (기본)"):entry.name,entry.name);
                const int idx=list->findData(prefer);if(idx>=0)list->setCurrentIndex(idx);
                status->setText(QStringLiteral("%1 / %2개 · 기본 프리셋: %3").arg(observed->catalog.entries.size()).arg(preset::MaxPresets)
                    .arg(observed->catalog.defaultName.isEmpty()?QStringLiteral("지정 없음"):observed->catalog.defaultName));
            }else status->setText(QStringLiteral("프리셋 저장소를 열 수 없습니다. 기존 파일을 보존합니다. ")+observed->diagnostic);
            enable();
        };
        const auto warn=[=](const QString &message){status->setText(message);};
        const auto commit=[=](const preset::Catalog &next,const QString &prefer){
            const auto result=preset::writeCatalog(*observed,next);
            *observed=preset::readCatalog(path);refresh(prefer);
            if(!result.ok())warn(QStringLiteral("저장 실패 · 기존 파일 보호: ")+result.diagnostic);
            return result.ok()&&observed->ok();
        };
        const auto name=[=](const QString &initial)->std::optional<QString>{
            bool ok=false;const auto value=QInputDialog::getText(dialog,QStringLiteral("프리셋 이름"),QStringLiteral("이름 (최대 80자)"),QLineEdit::Normal,initial,&ok);
            if(!ok)return {};
            const auto normalized=preset::normalizeName(value);
            if(!preset::validName(normalized)){warn(QStringLiteral("유효한 이름을 입력하세요."));return {};}
            return normalized;
        };
        const auto confirm=[=](const QString &message){
            return QMessageBox::question(dialog,QStringLiteral("프리셋 확인"),message,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
        };
        connect(list,qOverload<int>(&QComboBox::currentIndexChanged),panel,[=](int){enable();});
        connect(reload,&QPushButton::clicked,panel,[=]{const auto keep=selected();*observed=preset::readCatalog(path);refresh(keep);});
        connect(save,&QPushButton::clicked,panel,[=]{
            const auto n=name({});if(!n)return;preset::Value v;QString why;
            if(!capturePreset(v,why)){warn(why);return;}
            auto next=observed->catalog;if(!next.add(*n,v)){warn(QStringLiteral("중복 이름 또는 저장 한도를 확인하세요."));return;}
            commit(next,*n);
        });
        connect(overwrite,&QPushButton::clicked,panel,[=]{
            const auto n=selected();if(!confirm(QStringLiteral("선택한 프리셋의 설정을 현재 설정으로 덮어쓸까요?")))return;
            preset::Value v;QString why;if(!capturePreset(v,why)){warn(why);return;}
            auto next=observed->catalog;if(next.replace(n,v))commit(next,n);
        });
        connect(rename,&QPushButton::clicked,panel,[=]{
            const auto old=selected();const auto n=name(old);if(!n)return;
            auto next=observed->catalog;if(!next.rename(old,*n)){warn(QStringLiteral("중복 이름을 확인하세요."));return;}commit(next,*n);
        });
        connect(duplicate,&QPushButton::clicked,panel,[=]{
            const auto old=selected();const auto n=name(old+QStringLiteral(" 복사"));if(!n)return;
            auto next=observed->catalog;if(!next.duplicate(old,*n)){warn(QStringLiteral("중복 이름 또는 저장 한도를 확인하세요."));return;}commit(next,*n);
        });
        connect(remove,&QPushButton::clicked,panel,[=]{
            const auto n=selected();if(!confirm(QStringLiteral("선택한 프리셋을 삭제할까요? 대본은 변경하지 않습니다.")))return;
            auto next=observed->catalog;if(next.remove(n))commit(next,{});
        });
        connect(makeDefault,&QPushButton::clicked,panel,[=]{
            const auto n=selected();auto next=observed->catalog;if(next.setDefault(n))commit(next,n);
        });
        connect(clearDefault,&QPushButton::clicked,panel,[=]{
            const auto n=selected();auto next=observed->catalog;if(next.setDefault({}))commit(next,n);
        });
        connect(exportFile,&QPushButton::clicked,panel,[=]{
            const auto n=selected();const auto now=preset::readCatalog(path);
            if(!now.ok()||!txt::sameStamp(now.stamp,observed->stamp)){
                *observed=now;refresh(n);warn(QStringLiteral("프리셋 목록이 변경되었습니다. 다시 선택하세요."));return;
            }
            const int index=observed->catalog.indexOf(n);if(index<0)return;
            const auto destination=choosePresetFile(dialog,true);if(destination.isEmpty())return;
            QString why;
            if(!exportPresetFile(destination,observed->catalog.entries[index],why)){warn(QStringLiteral("내보내기 실패 · ")+why);return;}
            warn(QStringLiteral("TXT 내보내기 완료 · 이 OS의 단축키는 포함하지 않습니다."));
        });
        connect(importFile,&QPushButton::clicked,panel,[=]{
            const auto source=choosePresetFile(dialog,false);if(source.isEmpty())return;
            if(QFileInfo(source).size()>preset::MaxPortableBytes){warn(QStringLiteral("프리셋 파일은 최대 64KiB입니다."));return;}
            const auto file=txt::readFile(source);
            if(!file.ok()){warn(QStringLiteral("파일 읽기 실패 · ")+file.diagnostic);return;}
            const auto imported=preset::decodePortable(file.bytes);
            if(!imported.ok()){warn(QStringLiteral("가져오기 실패 · ")+imported.diagnostic);return;}
            auto n=imported.entry.name;
            if(observed->catalog.indexOf(n)>=0){
                auto initial=n+QStringLiteral(" (가져옴)");
                if(!preset::validName(initial)||observed->catalog.indexOf(initial)>=0)initial.clear();
                const auto chosen=name(initial);if(!chosen)return;n=*chosen;
                if(observed->catalog.indexOf(n)>=0){warn(QStringLiteral("이미 같은 이름이 있습니다. 기존 프리셋은 변경하지 않습니다."));return;}
            }
            QMessageBox review(dialog);review.setObjectName("presetImportReview");review.setTextFormat(Qt::PlainText);
            review.setWindowTitle(QStringLiteral("프리셋 가져오기 확인"));
            review.setIcon(imported.legacy?QMessageBox::Warning:QMessageBox::Question);
            review.setText((imported.legacy?QStringLiteral("기존 v1.2.7 JSON 변환: "):QStringLiteral("신규 TXT 프리셋: "))+n);
            review.setInformativeText(QStringLiteral("목록에 새 프리셋으로만 저장합니다. 현재 대본·단축키·시작 기본값은 변경하지 않습니다.")+
                (imported.warnings.isEmpty()?QString():QStringLiteral("\n일부 기존 설정은 환산 또는 제외됩니다. 세부 내역을 확인하세요.")));
            if(!imported.warnings.isEmpty())review.setDetailedText(imported.warnings.join(u'\n'));
            review.setStandardButtons(QMessageBox::Yes|QMessageBox::No);review.setDefaultButton(QMessageBox::No);
            if(review.exec()!=QMessageBox::Yes)return;
            const auto currentSource=txt::readFile(file.stamp.path);
            if(!currentSource.ok()||!txt::sameStamp(file.stamp,currentSource.stamp)){
                warn(QStringLiteral("검토 중 원본 프리셋이 변경되었습니다. 다시 가져오세요."));return;
            }
            auto next=observed->catalog;
            if(!next.add(n,imported.entry.value)){warn(QStringLiteral("중복 이름 또는 저장 한도를 확인하세요."));return;}
            if(commit(next,n))warn(QStringLiteral("가져오기 완료 · 현재 대본에는 적용하지 않았습니다.")+
                (imported.legacy?QStringLiteral(" 기존 JSON 변환본입니다."):QString()));
        });
        connect(apply,&QPushButton::clicked,panel,[=]{
            const auto n=selected();const int index=observed->catalog.indexOf(n);
            if(index<0||!confirm(QStringLiteral("선택한 프리셋을 현재 대본에 적용할까요? 대본 내용과 기존 개별 강조 서식은 유지합니다. 아직 적용하지 않은 단축키 변경은 버립니다.")))return;
            const auto now=preset::readCatalog(path);
            if(!now.ok()||!txt::sameStamp(now.stamp,observed->stamp)){*observed=now;refresh(n);warn(QStringLiteral("프리셋 목록이 변경되었습니다. 다시 선택하세요."));return;}
            QString why;
            if(!applyPresetValue(observed->catalog.entries[index].value,why)){warn(why);return;}
            onApplied();refresh(n);warn(QStringLiteral("선택 프리셋 적용 완료"));
        });
        connect(reset,&QPushButton::clicked,panel,[=]{
            if(!confirm(QStringLiteral("현재 전체 설정과 단축키를 공장 기본값으로 되돌릴까요? 대본, 개별 서식, 저장 프리셋과 시작 기본 지정은 유지됩니다. 아직 적용하지 않은 단축키 변경은 버립니다.")))return;
            QString why;if(!applyPresetValue(factoryPreset(),why)){warn(why);return;}
            onApplied();refresh(selected());warn(QStringLiteral("공장 기본값 적용 완료"));
        });
        refresh({});return panel;
    }
    bool showProductSettings(int initialPage=0){
        bool applied=false;
        QScopedValueRollback<bool> settingsGuard(geometrySettingsOpen_,storageSchema_==txt::OutputSchema::Geometry);
        QDialog dialog(this);dialog.setObjectName("productSettingsDialog");dialog.setWindowTitle(QStringLiteral("환경설정"));
        const auto *display=screen();
        const QSize available=display?display->availableGeometry().size():QSize(900,600);
        dialog.resize(std::min(900,std::max(460,available.width()-32)),std::min(620,std::max(320,available.height()-64)));
        auto *layout=new QVBoxLayout(&dialog);
        auto *title=new QLabel(QStringLiteral("환경설정"));QFont heading=title->font();heading.setBold(true);heading.setPointSizeF(std::max(12.0,heading.pointSizeF()+2));title->setFont(heading);layout->addWidget(title);
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        auto *nav=new QListWidget;nav->setObjectName("settingsNavigation");nav->setAccessibleName(QStringLiteral("환경설정 분류"));
        nav->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Expanding);
        nav->setFixedWidth(nav->fontMetrics().horizontalAdvance(QStringLiteral("재생 · 단축키"))+48);
        nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);body->addWidget(nav);
        auto *stack=new QStackedWidget;stack->setObjectName("settingsPages");body->addWidget(stack,1);
        auto page=[&](const QString &title,const QString &description){
            auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
            scroll->setAccessibleName(title);
            auto *w=new QWidget;auto *v=new QVBoxLayout(w);
            auto *h=new QLabel(title);QFont font=h->font();font.setBold(true);h->setFont(font);v->addWidget(h);
            auto *l=new QLabel(description);l->setWordWrap(true);v->addWidget(l);v->addStretch();
            scroll->setWidget(w);stack->addWidget(scroll);
            auto *item=new QListWidgetItem(title,nav);item->setSizeHint(QSize(0,nav->fontMetrics().lineSpacing()+18));
            return v;
        };
        connect(nav,&QListWidget::currentRowChanged,stack,&QStackedWidget::setCurrentIndex);
        refreshScreenInventory();
        auto *screensPage=page(QStringLiteral("화면 · 송출"),QStringLiteral("상단 모니터 메뉴에서 송출 대상을 선택합니다. 모니터가 한 대면 창모드, 여러 대면 전체화면으로 시작합니다. 송출 중 전체화면 버튼으로 전환할 수 있습니다."));
        auto *screenDetail=new QLabel(monitorDescription());screenDetail->setTextFormat(Qt::PlainText);screenDetail->setWordWrap(true);screensPage->insertWidget(2,screenDetail);
        auto *dpi=new QLabel;dpi->setObjectName("settingsDpiInfo");dpi->setTextFormat(Qt::PlainText);dpi->setWordWrap(true);
        if(display)dpi->setText(QStringLiteral("운영 화면 · 논리 작업영역 %1 × %2 · DPR %3 · 논리 DPI %4")
            .arg(available.width()).arg(available.height()).arg(display->devicePixelRatio(),0,'f',2).arg(display->logicalDotsPerInch(),0,'f',1));
        else dpi->setText(QStringLiteral("운영 화면 배율 정보 없음"));
        screensPage->insertWidget(3,dpi);
        GeometryControls *controls=nullptr;
        const auto reloadGeometry=[&]{
            if(storageSchema_!=txt::OutputSchema::Geometry)return;
            if(controls){screensPage->removeWidget(controls);delete controls;}
            controls=new GeometryControls(outputGeometry_.value_or(output::Geometry{}),
                [this](const output::Geometry &value){return setOutputGeometry(value);},
                [this]{return selectedMonitorRatio();});
            controls->setObjectName("productGeometryControls");screensPage->insertWidget(4,controls);
        };
        reloadGeometry();
        auto *markerHint=new QLabel(QStringLiteral("프리뷰에서는 마커를 항상 표시합니다. 실제 송출 표시 여부는 이 PC에 저장됩니다."));
        markerHint->setWordWrap(true);screensPage->insertWidget(screensPage->count()-1,markerHint);
        auto *showMarkers=new QCheckBox(QStringLiteral("실제 송출 화면 여백에 마커 표시"));showMarkers->setObjectName("showOutputMarkers");showMarkers->setChecked(showOutputMarkers_);
        screensPage->insertWidget(screensPage->count()-1,showMarkers);
        connect(showMarkers,&QCheckBox::toggled,&dialog,[this,showMarkers](bool show){
            if(!setMarkerVisibility(show)){QSignalBlocker guard(showMarkers);showMarkers->setChecked(showOutputMarkers_);markerMessage(QStringLiteral("마커 표시 설정 저장 실패"));}
        });
        auto *keys=page(QStringLiteral("재생 · 단축키"),QStringLiteral("운영 및 파일·편집 단축키를 함께 검증합니다. 적용하지 않은 변경은 닫을 때 저장되지 않습니다."));
        std::function<void()> reloadKeys;
        keys->insertWidget(keys->count()-1,createKeysPanel(&dialog,reloadKeys));
        auto *presets=page(QStringLiteral("프리셋"),QStringLiteral("현재 적용된 설정을 저장하고 관리합니다."));
        presets->insertWidget(presets->count()-1,createPresetPanel(&dialog,[&]{
            applied=true;reloadGeometry();reloadKeys();
            const QSignalBlocker guard(showMarkers);showMarkers->setChecked(showOutputMarkers_);
        }));
        page(QStringLiteral("파일 · 복구"),QStringLiteral("TXT 저장·불러오기와 10초 간격 별도 자동 복구를 지원합니다. 자동 복구는 일반 저장을 대신하지 않습니다."));
        auto *advanced=page(QStringLiteral("고급 · 진단"),QStringLiteral("현재 엔진의 성능 진단을 확인할 수 있습니다."));
        advanced->insertWidget(advanced->count()-1,diagnostics_);diagnostics_->show();
        refreshStatus();refreshMetrics();
        auto *notice=new QLabel(QStringLiteral("화면 설정과 프리셋 변경은 즉시 반영됩니다. 단축키는 적용 버튼으로 저장합니다."));notice->setWordWrap(true);layout->addWidget(notice);
        auto *close=new QDialogButtonBox(QDialogButtonBox::Close);close->button(QDialogButtonBox::Close)->setText(QStringLiteral("닫기"));layout->addWidget(close);connect(close,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        nav->setCurrentRow(std::clamp(initialPage,0,4));nav->setFocus(Qt::TabFocusReason);
        dialog.exec();diagnostics_->hide();diagnostics_->setParent(this);setFocus();return applied;
    }
    void loadLineKeys(){
        if(isolatedRun())return;
        QSettings settings;
        if(settings.contains("OperatorKeysV1/table")){
            decodeOperatorKeys(settings.value("OperatorKeysV1/table").toStringList(),operatorKeys_,lineKeys_);
            return; // malformed new table uses safe defaults, not old settings
        }
        settings.beginGroup("EngineLabLineKeysR1");LineKeys candidate;
        for(int i=0;i<4;++i)candidate.keys[i]=normalizedShortcut(QKeySequence::fromString(settings.value(QString("key%1").arg(i),candidate.keys[i].toString(QKeySequence::PortableText)).toString(),QKeySequence::PortableText));
        for(int i=0;i<2;++i)candidate.counts[i]=settings.value(QString("count%1").arg(i),candidate.counts[i]).toInt();
        auto migrated=operatorKeys_;
        if(fillLegacyOperatorDefaults(migrated,candidate,true)){operatorKeys_=migrated;lineKeys_=candidate;}
    }
    void loadEditKeys(){
        if(isolatedRun())return;
        QSettings settings;
        const auto operatorValues=settings.value("OperatorKeysV1/table").toStringList();
        const bool oldPin=!settings.contains("OperatorKeysV1/table")||operatorValues.size()==13;
        if(settings.contains("EditKeysV1/table")&&
           decodeEditKeysWithPinMigration(settings.value("EditKeysV1/table").toStringList(),operatorKeys_,lineKeys_,editKeys_,oldPin))return;
        // A missing/malformed edit table must not steal an existing operator
        // key when the new formatting defaults are supplied.
        decodeEditKeys(encodeEditKeys(EditKeys{}).mid(0,int(firstFormatAction)),operatorKeys_,lineKeys_,editKeys_);
    }
    void updateEditKeys(){
        const std::array<const char*,4> names{"fileNew","fileOpen","fileSave","fileSaveAs"};
        for(size_t i=0;i<names.size();++i)if(auto *a=findChild<QAction*>(names[i]))a->setShortcut(editKeys_.keys[i]);
        if(findKey_)findKey_->setKey(editKeys_.keys[size_t(EditAction::Find)]);
        if(auto *b=findChild<QPushButton*>("undoEdit"))b->setToolTip(QStringLiteral("실행 취소 · ")+editKeys_.label(EditAction::Undo));
        if(auto *b=findChild<QPushButton*>("redoEdit"))b->setToolTip(QStringLiteral("다시 실행 · ")+editKeys_.label(EditAction::Redo));
        if(auto *b=findChild<QPushButton*>("showFind"))b->setToolTip(QStringLiteral("찾기 · ")+editKeys_.label(EditAction::Find));
        const std::array<QString,4> labels{QStringLiteral("굵게"),QStringLiteral("기울임"),QStringLiteral("밑줄"),QStringLiteral("취소선")};
        for(size_t i=0;i<labels.size();++i)if(auto *b=findChild<QPushButton*>(formatButtonNames[i])){
            const auto key=editKeys_.label(EditAction(firstFormatAction+i));
            b->setToolTip(labels[i]+QStringLiteral(" · ")+(key.isEmpty()?QStringLiteral("단축키 미지정"):key));
        }
    }
    QWidget *createKeysPanel(QDialog *dialog,std::function<void()> &reloadKeys){
        auto *panel=new QWidget(dialog);panel->setObjectName("inlineKeysPanel");
        auto *root=new QVBoxLayout(panel);root->setContentsMargins(0,0,0,0);
        auto *opGroup=new QGroupBox(QStringLiteral("운영 단축키"),panel);root->addWidget(opGroup);
        auto *opForm=new QFormLayout(opGroup);opForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        std::array<QKeySequenceEdit*,size_t(OperatorAction::Count)> opEdits{};
        const std::array<QString,size_t(OperatorAction::Count)> opNames{QStringLiteral("재생/정지"),QStringLiteral("감속 1"),QStringLiteral("가속 1"),QStringLiteral("보호 역방향 감속"),QStringLiteral("처음 이동"),QStringLiteral("송출 시작/종료"),QStringLiteral("전체화면/창모드"),QStringLiteral("송출창 항상 위 ON/OFF"),QStringLiteral("감속 2"),QStringLiteral("가속 2")};
        for(size_t i=0;i<opEdits.size();++i){
            opEdits[i]=new QKeySequenceEdit(operatorKeys_.keys[i],panel);opEdits[i]->setMaximumSequenceLength(1);opEdits[i]->setClearButtonEnabled(optionalOperator(i));
            opEdits[i]->setObjectName(QStringLiteral("operatorKey%1").arg(int(i)));opForm->addRow(opNames[i],opEdits[i]);
        }
        std::array<QSpinBox*,2> steps{};
        for(size_t i=0;i<steps.size();++i){
            steps[i]=new QSpinBox(panel);steps[i]->setRange(1,100);steps[i]->setValue(operatorKeys_.speedSteps[i]);
            steps[i]->setObjectName(QStringLiteral("speedStep%1").arg(int(i+1)));opForm->addRow(QStringLiteral("감속·가속 %1 조절량").arg(int(i+1)),steps[i]);
        }
        std::array<QKeySequenceEdit*,4> keys{};std::array<QSpinBox*,2> counts{};
        const std::array<QString,4> names{QStringLiteral("이동 1 — 이전"),QStringLiteral("이동 1 — 다음"),QStringLiteral("이동 2 — 이전"),QStringLiteral("이동 2 — 다음")};
        for(int i=0;i<4;++i){
            keys[i]=new QKeySequenceEdit(lineKeys_.keys[i],panel);keys[i]->setMaximumSequenceLength(1);keys[i]->setObjectName(QStringLiteral("lineKey%1").arg(i));opForm->addRow(names[i],keys[i]);
            if(i%2){counts[i/2]=new QSpinBox(panel);counts[i/2]->setObjectName(QStringLiteral("lineCount%1").arg(i/2+1));counts[i/2]->setRange(1,100);counts[i/2]->setValue(lineKeys_.counts[i/2]);opForm->addRow(QStringLiteral("한 번에 이동할 줄 수"),counts[i/2]);}
        }
        auto *notice=new QLabel(QStringLiteral("숫자+Enter 마커 이동 / Esc 마커 취소·송출 종료는 고정입니다. OS 전역 키와의 충돌은 실제 OS에서 확인하세요."),panel);
        notice->setWordWrap(true);opForm->addRow(notice);
        auto *opReset=new QPushButton(QStringLiteral("운영 기본값 복원"),panel);opReset->setObjectName("operatorKeysReset");opForm->addRow(opReset);
        auto *editGroup=new QGroupBox(QStringLiteral("파일 · 편집 단축키"),panel);root->addWidget(editGroup);
        auto *editForm=new QFormLayout(editGroup);editForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        const std::array<QString,size_t(EditAction::Count)> editNames{QStringLiteral("새 파일"),QStringLiteral("열기"),QStringLiteral("저장"),QStringLiteral("다른 이름 저장"),
            QStringLiteral("찾기"),QStringLiteral("실행 취소"),QStringLiteral("다시 실행"),QStringLiteral("잘라내기"),QStringLiteral("복사"),
            QStringLiteral("일반 붙여넣기"),QStringLiteral("전체 선택"),
            QStringLiteral("굵게"),QStringLiteral("기울임"),QStringLiteral("밑줄"),QStringLiteral("취소선")};
        std::array<QKeySequenceEdit*,size_t(EditAction::Count)> edits{};
        for(size_t i=0;i<edits.size();++i){
            edits[i]=new QKeySequenceEdit(editKeys_.keys[i],panel);edits[i]->setMaximumSequenceLength(1);edits[i]->setClearButtonEnabled(i>=firstFormatAction);edits[i]->setObjectName(QStringLiteral("editKey%1").arg(int(i)));editForm->addRow(editNames[i],edits[i]);
        }
        auto *editNotice=new QLabel(QStringLiteral("대본 입력 보호: Ctrl/Cmd 조합 또는 F키만 허용합니다. 표준 키와 운영 키 충돌을 검사합니다. 편집 변경은 대본 편집창에만 적용됩니다. 서식 단축키는 비워 둘 수 있습니다."),panel);
        editNotice->setWordWrap(true);editForm->addRow(editNotice);
        auto *editReset=new QPushButton(QStringLiteral("편집 기본값 복원"),panel);editReset->setObjectName("editKeysReset");editForm->addRow(editReset);
        auto *status=new QLabel(QStringLiteral("단축키는 적용 버튼을 누르면 함께 저장됩니다."),panel);status->setObjectName("inlineKeyStatus");status->setWordWrap(true);root->insertWidget(0,status);
        auto *apply=new QPushButton(QStringLiteral("단축키 적용"),panel);apply->setObjectName("applyInlineKeys");root->insertWidget(1,apply);
        const auto fillOperator=[=](const OperatorKeys &o,const LineKeys &l){
            for(size_t i=0;i<opEdits.size();++i)opEdits[i]->setKeySequence(o.keys[i]);
            for(int i=0;i<4;++i)keys[i]->setKeySequence(l.keys[i]);
            for(int i=0;i<2;++i){counts[i]->setValue(l.counts[i]);steps[i]->setValue(o.speedSteps[i]);}
        };
        const auto fillEdit=[=](const EditKeys &e){for(size_t i=0;i<edits.size();++i)edits[i]->setKeySequence(e.keys[i]);};
        reloadKeys=[=]{fillOperator(operatorKeys_,lineKeys_);fillEdit(editKeys_);status->setText(QStringLiteral("현재 적용된 단축키"));};
        connect(opReset,&QPushButton::clicked,panel,[=]{fillOperator(OperatorKeys{},LineKeys{});});
        connect(editReset,&QPushButton::clicked,panel,[=]{fillEdit(EditKeys{});});
        connect(apply,&QPushButton::clicked,panel,[=]{
            OperatorKeys o;LineKeys c;EditKeys e;
            for(size_t i=0;i<opEdits.size();++i)o.keys[i]=normalizedShortcut(opEdits[i]->keySequence());
            for(int i=0;i<4;++i)c.keys[i]=normalizedShortcut(keys[i]->keySequence());
            for(int i=0;i<2;++i){c.counts[i]=counts[i]->value();o.speedSteps[i]=steps[i]->value();}
            for(size_t i=0;i<edits.size();++i)e.keys[i]=normalizedShortcut(edits[i]->keySequence());
            const auto error=allKeyError(o,c,e);
            if(!error.isEmpty()){status->setText(QStringLiteral("적용하지 않았습니다 · ")+error);return;}
            const auto single=[](const QKeySequence &k){return (k[0].keyboardModifiers()&~Qt::KeypadModifier)==Qt::NoModifier;};
            bool risky=single(o.keys[size_t(OperatorAction::Reverse)]);
            for(const auto &k:c.keys)risky|=single(k);
            if(risky&&QMessageBox::question(dialog,QStringLiteral("오조작 주의"),QStringLiteral("역재생 또는 줄 이동에 단일 키를 지정하면 방송 중 오조작 위험이 있습니다. 저장할까요?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            if(!isolatedRun()){QSettings settings;if(!writePresetPreferences(settings,o,c,e)){status->setText(QStringLiteral("저장 실패 · 현재 단축키를 유지합니다."));return;}}
            operatorKeys_=o;lineKeys_=c;editKeys_=e;updateKeyHint();updateEditKeys();status->setText(QStringLiteral("운영 및 편집 단축키 적용 완료"));
        });
        return panel;
    }
    void updateKeyHint(){
        const auto &o=operatorKeys_;
        keyHint_->setText(QStringLiteral("%1 재생/정지 · %2/%3 속도 · %4 역방향 감속 · %5 처음 | %6 / %7 : %8줄 · %9 / %10 : %11줄 | %12 송출 · %13 전체화면 · %14 항상 위 · 숫자+Enter 마커 이동 · Esc 입력 취소/송출 종료")
            .arg(o.label(OperatorAction::Play)).arg(o.label(OperatorAction::Slower)).arg(o.label(OperatorAction::Faster))
            .arg(o.label(OperatorAction::Reverse)).arg(o.label(OperatorAction::Start))
            .arg(lineKeys_.keys[0].toString(QKeySequence::NativeText)).arg(lineKeys_.keys[1].toString(QKeySequence::NativeText)).arg(lineKeys_.counts[0])
            .arg(lineKeys_.keys[2].toString(QKeySequence::NativeText)).arg(lineKeys_.keys[3].toString(QKeySequence::NativeText)).arg(lineKeys_.counts[1])
            .arg(o.label(OperatorAction::Output)).arg(o.label(OperatorAction::Fullscreen)).arg(o.label(OperatorAction::Topmost).isEmpty()?QStringLiteral("미지정"):o.label(OperatorAction::Topmost)));
        keyHint_->setText(keyHint_->text()+QStringLiteral("\n속도 1: %1 / %2 (%3) · 속도 2: %4 / %5 (%6) · 보호 역방향 감속: %7")
            .arg(o.label(OperatorAction::Slower)).arg(o.label(OperatorAction::Faster)).arg(o.speedSteps[0])
            .arg(o.label(OperatorAction::Slower2).isEmpty()?QStringLiteral("미지정"):o.label(OperatorAction::Slower2))
            .arg(o.label(OperatorAction::Faster2).isEmpty()?QStringLiteral("미지정"):o.label(OperatorAction::Faster2))
            .arg(o.speedSteps[1]).arg(o.speedSteps[0]));
        speed_->setSingleStep(o.speedSteps[0]);
        if(auto *b=findChild<QPushButton*>("transportSlower"))b->setToolTip(QStringLiteral("감속 1 · -%1 · %2").arg(o.speedSteps[0]).arg(o.label(OperatorAction::Slower)));
        if(auto *b=findChild<QPushButton*>("transportFaster"))b->setToolTip(QStringLiteral("가속 1 · +%1 · %2").arg(o.speedSteps[0]).arg(o.label(OperatorAction::Faster)));
        if(topmostButton_)topmostButton_->setToolTip(QStringLiteral("송출창 항상 위 · ")+(o.label(OperatorAction::Topmost).isEmpty()?QStringLiteral("단축키 미지정"):o.label(OperatorAction::Topmost)));
        if(fullscreenButton_)fullscreenButton_->setToolTip(o.label(OperatorAction::Fullscreen)+QStringLiteral(" · 송출창 더블클릭"));
        if(auto *button=findChild<QPushButton*>("output"))button->setToolTip(o.label(OperatorAction::Output)+QStringLiteral(" 송출 시작/종료 · Esc 송출 종료"));
    }
    void goStart(){historyFinalize(history::Boundary::Reset);pendingFollow_=-1;playback_.reset();syncEditorFromPreview();refreshControls();refreshReadingTimes();}
    void moveLines(int n){
        if(!snapshot_)return;pendingFollow_=-1;
        double p=playback_.position();for(int i=0;i<std::abs(n);++i)p=snapshot_->step(p,n>0?1:-1);
        playback_.manualSeek(p);syncEditorFromPreview();
    }
    void followEditor(int offset){
        if(syncing_||playback_.mode()!=Playback::Mode::Paused)return;
        if(!snapshot_||snapshot_->generation!=revision_){playback_.noteManualMove();pendingFollow_=offset;return;}
        pendingFollow_=-1;playback_.manualSeek(snapshot_->positionFor(offset));
    }
    void followEditorScroll(){
        if(syncing_||playback_.mode()!=Playback::Mode::Paused)return;
        followEditor(editor_->cursorForPosition(QPoint(editor_->viewport()->width()/2,editor_->viewport()->height()/2)).position());
    }
    int readOffset()const{
        if(!snapshot_)return 0;
        return std::clamp(mapOffset(snapshot_->anchorAt(playback_.position()),edits_),0,editor_->document()->characterCount()-1);
    }
    void syncEditorFromPreview(bool moveCaret=true){
        if(syncing_||!snapshot_)return;
        if(playback_.mode()!=Playback::Mode::Paused&&!followEditorToggle_->isChecked())return;
        if(moveCaret&&snapshot_->generation!=revision_)return;
        syncing_=true;QTextCursor c(editor_->document());c.setPosition(readOffset());
        // During playback scroll only: do not replace a selection, caret, or IME target.
        if(moveCaret&&playback_.mode()==Playback::Mode::Paused)editor_->setTextCursor(c);
        auto *bar=editor_->verticalScrollBar();
        const int delta=editor_->cursorRect(c).center().y()-editor_->viewport()->height()/2;
        if(std::abs(delta)>1)bar->setValue(std::clamp(bar->value()+delta,bar->minimum(),bar->maximum()));
        syncing_=false;
    }
    void previewNavigate(double delta){
        if(playback_.mode()!=Playback::Mode::Paused)return;
        pendingFollow_=-1;playback_.manualSeek(playback_.position()+delta);syncEditorFromPreview();
    }
    Surface *makeSurface(QQuickWindow *w){
        auto *s=new Surface(w->contentItem());auto resize=[s,w]{s->setSize(QSizeF(w->width(),w->height()));};
        connect(w,&QQuickWindow::widthChanged,s,resize);connect(w,&QQuickWindow::heightChanged,s,resize);resize();return s;
    }
    ToolbarFormat currentToolbarFormat()const{
        auto c=editor_->textCursor();
        if(c.hasSelection()){const int first=c.selectionStart();c.setPosition(first);c.setPosition(std::min(first+1,editor_->document()->characterCount()-1),QTextCursor::KeepAnchor);const auto f=c.charFormat();return toolbarFormat(*editor_->document(),f,rowFactor(editor_->document()->findBlock(first)));}
        return toolbarFormat(*editor_->document(),editor_->currentCharFormat(),rowFactor(c.block()));
    }
    static void showSwatch(QPushButton *button,const QString &label,const QColor &color){
        const QString text=label+" "+(color.isValid()?color.name(QColor::HexRgb).toUpper():QStringLiteral("없음"));
        if(button->text()==text)return;
        button->setText(text);QPixmap swatch(14,14);swatch.fill(color.isValid()?color:QColor(Qt::transparent));
        if(!color.isValid()){QPainter p(&swatch);p.setPen(Qt::gray);p.drawRect(0,0,13,13);p.drawLine(0,13,13,0);}
        button->setIcon(QIcon(swatch));
    }
    void refreshFavoriteButtons(){
        for(size_t i=0;i<favoriteButtons_.size();++i)paletteSwatch(favoriteButtons_[i],favoriteColors_[i],
            (i<6?QStringLiteral("글자색 즐겨찾기 %1").arg(int(i+1)):QStringLiteral("글자 음영 즐겨찾기 %1").arg(int(i-4))));
    }
    void applyProductColor(int kind,QColor color,const QTextCursor &cursor){
        if(!color.isValid())return;
        if(kind==2){setPromptBackground(color);return;}
        QTextCharFormat patch;if(kind==0)patch.setForeground(color);else patch.setBackground(color);
        applyCharacter(*editor_->document(),cursor,patch);
    }
    void openProductColor(int kind){
        const auto cursor=editor_->textCursor();const auto rev=revision_;auto *doc=editor_->document();
        const auto f=currentToolbarFormat();const QColor initial=kind==0?f.foreground:kind==1?(f.background.isValid()?f.background:QColor(Qt::yellow)):background_;
        const QString title=kind==0?QStringLiteral("글자색"):kind==1?QStringLiteral("글자 음영"):QStringLiteral("프롬프터 배경색");
        ProductColorDialog dialog(this,title,initial,favoriteColors_,kind==1?6:0,kind==0?6:kind==1?4:0);
        const bool accepted=dialog.exec()==QDialog::Accepted;
        if(editor_->document()!=doc||revision_!=rev)return; // Never apply stale selections.
        {QScopedValueRollback<bool> guard(syncing_,true);editor_->setTextCursor(cursor);}
        if(!accepted)return;
        if(dialog.favorites()!=favoriteColors_){
            if(!isolatedRun()){QSettings settings;if(!writeFavorites(settings,dialog.favorites())){QMessageBox::warning(this,QStringLiteral("저장 실패"),QStringLiteral("즐겨찾기 저장에 실패했습니다. 기존 색상과 즐겨찾기를 유지합니다."));return;}}
            favoriteColors_=dialog.favorites();refreshFavoriteButtons();
        }
        applyProductColor(kind,dialog.chosen(),cursor);queueToolbarRefresh();
    }
    void queueToolbarRefresh(){
        if(toolbarRefreshQueued_)return;
        toolbarRefreshQueued_=true;
        QTimer::singleShot(0,this,[this]{toolbarRefreshQueued_=false;refreshToolbar();});
    }
    // Match document.cpp eachBlock: no selection or exact whole selection
    // includes every paragraph (including a trailing empty block).
    // A partial selection ending at the next paragraph start excludes it.
    void refreshAlignmentToolbar(){
        const auto *doc=editor_->document();const auto cursor=editor_->textCursor();
        const int lo=cursor.hasSelection()?cursor.selectionStart():0;
        const int hi=cursor.hasSelection()?cursor.selectionEnd():doc->characterCount();
        const bool all=!cursor.hasSelection()||(lo==0&&hi==doc->characterCount()-1);
        auto horizontal=[](const QTextBlock &b){
            const auto a=b.blockFormat().alignment();
            if(a.testFlag(Qt::AlignHCenter))return Qt::AlignHCenter;
            if(a.testFlag(Qt::AlignRight))return Qt::AlignRight;
            if(a.testFlag(Qt::AlignJustify))return Qt::AlignJustify;
            return Qt::AlignLeft;
        };
        const auto first=doc->findBlock(lo);const auto active=first.isValid()?horizontal(first):Qt::AlignLeft;
        bool mixed=false;
        for(auto b=first;b.isValid()&&(all||b.position()<hi);b=b.next()){
            if(horizontal(b)!=active){mixed=true;break;}
        }
        const std::array<const char*,3> names{"alignLeft","alignCenter","alignRight"};
        const std::array<Qt::AlignmentFlag,3> values{Qt::AlignLeft,Qt::AlignHCenter,Qt::AlignRight};
        for(size_t i=0;i<names.size();++i){
            auto *button=findChild<QPushButton*>(names[i]);const QSignalBlocker blocker(button);
            button->setChecked(!mixed&&active==values[i]);
        }
        const QString scope=all?QStringLiteral("전체 대본"):QStringLiteral("선택 문단");
        const QString value=mixed?QStringLiteral("혼합 정렬"):active==Qt::AlignLeft?QStringLiteral("왼쪽"):active==Qt::AlignHCenter?QStringLiteral("가운데"):active==Qt::AlignRight?QStringLiteral("오른쪽"):QStringLiteral("기타 정렬");
        auto *label=findChild<QLabel*>("alignmentStatus");
        const QString message=scope+QStringLiteral(" · ")+value;
        if(label->text()!=message){label->setText(message);label->setAccessibleName(message);
            label->setToolTip(message+QStringLiteral("\n글자 일부만 선택해도 해당 문단 전체에 적용됩니다. 선택이 없으면 전체 대본에 적용됩니다."));}
        if(label->property("mixedAlignment").toBool()!=mixed){
            label->setProperty("mixedAlignment",mixed);label->setStyleSheet(mixed?QStringLiteral("color:#ffce81;"):QString());
        }
    }
    void applyToolbarAlignment(Qt::Alignment alignment){
        applyAlignment(*editor_->document(),editor_->textCursor(),alignment);
        refreshAlignmentToolbar();queueToolbarRefresh();
    }
    void refreshToolbar(){
        if(!editor_)return;
        QElapsedTimer measureToolbar;measureToolbar.start();
        const auto f=currentToolbarFormat();
        auto *font=findChild<QFontComboBox*>("font");auto *size=findChild<QSpinBox*>("size");
        auto *spacing=findChild<QDoubleSpinBox*>("spacing");auto *row=findChild<QDoubleSpinBox*>("row");
        auto *bold=findChild<QPushButton*>("bold");auto *italic=findChild<QPushButton*>("italic");auto *underline=findChild<QPushButton*>("underline");auto *strike=findChild<QPushButton*>("strike");
        auto *blank=findChild<QDoubleSpinBox*>("blank");
        const QSignalBlocker b0(font),b1(size),b2(spacing),b3(row),b4(bold),b5(italic),b6(underline),b7(strike),b8(blank);
        blank->setValue(blankFactor(*editor_->document()));
        // Only display changes here. Never write document formatting from this path.
        if(font->currentFont().family()!=f.font.family())font->setCurrentFont(f.font);
        size->setValue(f.size);spacing->setValue(f.spacing);row->setValue(f.row);bold->setChecked(f.bold);italic->setChecked(f.italic);underline->setChecked(f.underline);strike->setChecked(f.strike);
        showSwatch(findChild<QPushButton*>("color"),QStringLiteral("글자색"),f.foreground);
        showSwatch(findChild<QPushButton*>("shade"),QStringLiteral("글자 음영"),f.background);
        refreshAlignmentToolbar();
        const auto cursor=editor_->textCursor();
        MixedFields mixed{};
        if(cursor.hasSelection()){
            const int lo=cursor.selectionStart(),hi=cursor.selectionEnd();
            for(auto block=editor_->document()->findBlock(lo);block.isValid()&&block.position()<hi;block=block.next()){
                const double paragraphRow=rowFactor(block);
                mixed[3]|=std::abs(paragraphRow-f.row)>1e-9;
                for(auto it=block.begin();!it.atEnd();++it){
                    const auto fragment=it.fragment();
                    if(fragment.isValid()&&fragment.position()<hi&&fragment.position()+fragment.length()>lo)
                        compareFormats(mixed,f,toolbarFormat(*editor_->document(),fragment.charFormat(),paragraphRow));
                }
                // Empty paragraphs have a paragraph row factor but no visible glyph style.
                if(std::all_of(mixed.begin(),mixed.end(),[](bool v){return v;}))break;
            }
        }
        const auto fields=mixedFieldNames(mixed);
        auto *notice=findChild<QLabel*>("mixedFormat");
        const bool hasMixed=!fields.isEmpty();
        const QString message=hasMixed
            ?QStringLiteral("혼합 서식: %1\n첫 글자의 값 표시 · 변경한 항목만 선택 영역에 적용").arg(fields.join(QStringLiteral(", ")))
            :(cursor.hasSelection()?QStringLiteral("선택 영역: 동일 서식\n변경한 항목만 선택 영역에 적용"):QStringLiteral("커서 위치의 서식\n선택 없이 변경하면 전체 대본에 적용"));
        if(notice->text()!=message){notice->setText(message);notice->setToolTip(message);notice->setAccessibleName(message);}
        // The state is also conveyed in text; color is only a redundant cue.
        if(notice->property("mixedNotice").toBool()!=hasMixed){
            notice->setProperty("mixedNotice",hasMixed);
            notice->setStyleSheet(hasMixed?QStringLiteral("QLabel { color:#392700; background:#fff0c2; border:1px solid #bb8b26; border-radius:4px; }"):QString());
        }
        timing_.observeToolbar(measureToolbar.nsecsElapsed()/1e6);
    }
    void applyPromptBackground(QColor value){
        if(!value.isValid())return;
        value.setAlpha(255);background_=value;
        showSwatch(findChild<QPushButton*>("background"),QStringLiteral("프롬프터 배경"),background_);
        options();
    }
    void setPromptBackground(QColor value){
        if(!value.isValid())return;
        value.setAlpha(255);if(value==background_)return;
        auto &doc=*editor_->document();const auto before=background_;
        if(!doc.isUndoRedoEnabled()){applyPromptBackground(value);return;}
        // Separate custom command: no native glyph or paragraph changes.
        QTextCursor cursor(&doc);cursor.beginEditBlock();
        visualHistorySignal_=true;applyPromptBackground(value);
        doc.appendUndoItem(new BackgroundUndo([this](QColor c){visualHistorySignal_=true;applyPromptBackground(c);},before,value));
        cursor.endEditBlock();visualHistorySignal_=false;
    }
    void options(){
        preview_->setOptions(enter_,lead_);preview_->setBackground(background_);preview_->setLeadAppearance(outputGeometry_);
        if(outSurface_){outSurface_->setOptions(false,lead_,mirror_,mirrorY_);outSurface_->setBackground(background_);outSurface_->setLeadAppearance(outputGeometry_);}
    }
    static QJsonObject layoutGeometryKey(const std::optional<output::Geometry> &geometry){
        if(!geometry)return {};
        auto key=geometry->json();
        for(const auto *name:{"leadVisible","leadColor","leadOpacity","leadThicknessHalfPx"})key.remove(name);
        // An unused stored custom start does not affect layout in linked mode.
        if(geometry->startMode=="lead")key.remove("startPosition");
        return key;
    }
    // Shared validated controller for portable document geometry.
    bool applyOutputGeometry(std::optional<output::Geometry> geometry){
        if(geometry&&!geometry->valid())return false;
        const bool changed=layoutGeometryKey(outputGeometry_)!=layoutGeometryKey(geometry);
        outputGeometry_=std::move(geometry);syncGeometryLead();options();
        if(changed){
            QScopedValueRollback<bool> guard(syncing_,true);
            pendingFollow_=-1;invalidateLayout();startLayout();
        }
        return true;
    }
    // Native history entry for an already validated portable geometry value.
    bool setOutputGeometry(const output::Geometry &geometry){
        if(!geometry.valid())return false;
        if(outputGeometry_&&outputGeometry_->json()==geometry.json())return true;
        auto &doc=*editor_->document();const auto before=outputGeometry_;
        if(!doc.isUndoRedoEnabled())return applyOutputGeometry(geometry);
        QTextCursor cursor(&doc);cursor.beginEditBlock();
        visualHistorySignal_=true;
        applyOutputGeometry(geometry);
        doc.appendUndoItem(new GeometryUndo([this](std::optional<output::Geometry> value){
            visualHistorySignal_=true;applyOutputGeometry(std::move(value));
        },before,geometry));
        cursor.endEditBlock();visualHistorySignal_=false;
        return true;
    }
    void refreshControls(){
        historyObserve();
        if(historyDialog_&&historyDialog_->isVisible()){
            const bool allowed=historyDestructiveAllowed();
            if(allowed!=historyLastAllowed_||historyBusy()!=historyLastBusy_)historyControls();
        }
        const QSignalBlocker b(speed_);const int value=int(playback_.speed()),minimum=std::min(0,value);
        if(speed_->minimum()!=minimum)speed_->setMinimum(minimum);
        if(speed_->value()!=value)speed_->setValue(value);
        const QString label=playback_.mode()==Playback::Mode::Paused?QStringLiteral("재생"):QStringLiteral("정지");
        if(play_->text()!=label)play_->setText(label);
        if(monitorButton_){const bool allowed=!output_||!output_->isVisible();if(monitorButton_->isEnabled()!=allowed)monitorButton_->setEnabled(allowed);}
        if(gatherButton_){const bool active=output_&&output_->isVisible()&&!nativeClosePending_;if(gatherButton_->isEnabled()!=active)gatherButton_->setEnabled(active);}
        if(topmostButton_&&topmostButton_->isChecked()!=outputTopmost_){const QSignalBlocker guard(topmostButton_);topmostButton_->setChecked(outputTopmost_);}
        if(fullscreenButton_){const bool active=output_&&output_->isVisible()&&!nativeClosePending_;if(fullscreenButton_->isEnabled()!=active)fullscreenButton_->setEnabled(active);
            const auto label=outputFullscreen_&&active?QStringLiteral("창모드"):QStringLiteral("전체화면");if(fullscreenButton_->text()!=label)fullscreenButton_->setText(label);}
        if(auto *button=findChild<QPushButton*>("output")){
            const auto text=nativeClosePending_?(pendingGather_?QStringLiteral("송출창 모으는 중"):QStringLiteral("송출 종료 중")):
                output_&&output_->isVisible()?QStringLiteral("송출 종료"):QStringLiteral("송출 시작");
            if(button->text()!=text)button->setText(text);
            const bool live=output_&&output_->isVisible()&&!nativeClosePending_;
            if(button->property("outputLive").toBool()!=live){
                button->setProperty("outputLive",live);
                button->style()->unpolish(button);button->style()->polish(button);button->update();
            }
            if(button->isEnabled()==nativeClosePending_)button->setEnabled(!nativeClosePending_);
        }
    }
    bool meterExposed(QQuickWindow *w)const{
        return w&&w->isVisible()&&w->isExposed()&&(w!=previewWindow_||previewPane_->isVisible());
    }
    static double meterHz(QQuickWindow *w){
        const double hz=w&&w->screen()?w->screen()->refreshRate():0;
        return std::isfinite(hz)&&hz>0?hz:0;
    }
    void updateMeterContext(QQuickWindow *w,const std::shared_ptr<FrameMeter> &meter){
        meter->setContext(meterExposed(w),playback_.mode()!=Playback::Mode::Paused,meterHz(w));
    }
    static void attachMeter(QQuickWindow *w,Surface *surface,const std::shared_ptr<FrameMeter> &meter){
        surface->setFrameMeter(meter);
        QObject::connect(w,&QQuickWindow::frameSwapped,w,[meter]{meter->mark();},Qt::DirectConnection);
        QObject::connect(w,&QQuickWindow::sceneGraphInvalidated,w,[meter]{meter->invalidateScene();},Qt::DirectConnection);
        QObject::connect(w,&QWindow::visibleChanged,w,[meter](bool visible){if(!visible)meter->setContext(false,false,0);});
    }
    void invalidateLayout(){
        finishViewportHold();
        ++revision_;layoutDirty_=true;changeClock_.restart();worker_.cancel();priorityView_.reset();firstViewportMs_=-1;previewMeter_->cancelTiming();outputMeter_->cancelTiming();viewportHoldMs_=0;viewportHolds_=0;
        if(!syncing_&&editorView_->editingFocus()&&playback_.mode()==Playback::Mode::Paused)pendingFollow_=editor_->textCursor().position();
    }
    void startLayout(){
        if(worker_.busy()||!layoutDirty_)return;
        layoutDirty_=false;
        try{QElapsedTimer capture;capture.start();auto input=captureLayout(*editor_->document());input.outputGeometry=outputGeometry_;input.zeroWidthMarkers=true;
            for(auto &b:input.blocks)if(b.text.contains(u'#')&&markers::projectReadingBlock(b).block.text.trimmed().isEmpty())
                b.blankFactor=blankFactor(*editor_->document());
            captureMs_=capture.nsecsElapsed()/1e6;timing_.observeCapture(captureMs_);worker_.start(std::move(input),revision_,snapshot_,true,priorityAnchor());}
        catch(const std::exception &e){layoutError_=QString::fromUtf8(e.what());}
    }
    int priorityAnchor() const{
        if(pendingFollow_>=0&&playback_.mode()==Playback::Mode::Paused)return pendingFollow_;
        if(!snapshot_||playback_.position()<=0)return -1;
        if(playback_.position()>=snapshot_->end)return std::numeric_limits<int>::max();
        return mapOffset(snapshot_->anchorAt(playback_.position()),edits_);
    }
    double targetPosition(const Snapshot &next) const{
        if(pendingFollow_>=0&&playback_.mode()==Playback::Mode::Paused)return next.positionFor(pendingFollow_);
        // The geometry is authoritative from the first ready view. Subsequent
        // batches of that revision only add raster bytes, never remap again.
        if(snapshot_&&snapshot_->generation==next.generation)return playback_.position();
        return snapshot_?remapPosition(*snapshot_,next,playback_.position(),edits_):0;
    }
    void finishViewportHold(){
        if(holdingViewport_)viewportHoldMs_=std::max(viewportHoldMs_,holdClock_.nsecsElapsed()/1e6);
        holdingViewport_=false;
    }
    void beginViewportHold(){
        if(!holdingViewport_){holdingViewport_=true;++viewportHolds_;holdClock_.restart();}
        viewportHoldMs_=std::max(viewportHoldMs_,holdClock_.nsecsElapsed()/1e6);
    }
    void adoptGeometry(SnapshotPtr next,double pos){
        const bool changedGeneration=!snapshot_||snapshot_->generation!=next->generation;
        snapshot_=std::move(next);
        // A new geometry consumes the edit journal exactly once. The logical
        // cursor, playback extent and timeline use the same row positions as
        // both surfaces, even while other rows remain unrendered.
        if(changedGeneration){edits_.clear();playback_.setEnd(snapshot_->end);}
        playback_.seek(pos);
        pendingFollow_=-1;
    }
    void setDisplay(SnapshotPtr next,double pos){
        if(!next||!next->viewportReady(pos))return;
        if(next->generation==revision_&&firstViewportMs_<0){
            firstViewportMs_=changeClock_.nsecsElapsed()/1e6;
            updateMeterContext(previewWindow_,previewMeter_);
            updateMeterContext(output_.get(),outputMeter_);
            const auto now=FrameMeter::Clock::now();
            previewMeter_->arm(revision_,firstViewportMs_,now);
            outputMeter_->arm(revision_,firstViewportMs_,now);
        }
        if(displaySnapshot_!=next){
            displaySnapshot_=std::move(next);preview_->setSnapshot(displaySnapshot_);if(outSurface_)outSurface_->setSnapshot(displaySnapshot_);
        }
        displayPosition_=pos;preview_->setPosition(pos);if(outSurface_)outSurface_->setPosition(pos);
    }
    void cancelSharpOutput(){
        if(sharpCancel_)sharpCancel_->store(true,std::memory_order_relaxed);
        sharpCache_.reset();sharpFailedSource_.reset();if(!sharpJob_.valid())sharpJobSource_.reset();if(outSurface_)outSurface_->setSharpViewport({});
    }
    void refreshSharpOutput(){
        const bool active=output_&&output_->isVisible()&&outSurface_&&displaySnapshot_;
        const int scale=active?outputRasterScale(std::min(outSurface_->width()/displaySnapshot_->width,
            outSurface_->height()/displaySnapshot_->height),output_->devicePixelRatio()):1;
        const bool hide=active&&outSurface_->hidesMarkers();
        if(sharpJob_.valid()&&sharpJob_.wait_for(std::chrono::seconds(0))==std::future_status::ready){
            auto ready=sharpJob_.get();
            const bool cancelled=sharpCancel_&&sharpCancel_->load(std::memory_order_relaxed);
            sharpJobSource_.reset();
            if(cancelled)sharpFailedSource_.reset();
            if(!cancelled&&active&&scale>1&&ready&&ready->source==displaySnapshot_&&ready->scale==scale&&ready->hide==hide&&sharpJobSession_==outputSession_){
                sharpCache_=std::move(ready);sharpCacheSession_=outputSession_;outSurface_->setSharpViewport(sharpCache_);
            }
        }
        if(!active||scale==1){if(sharpCache_||sharpJob_.valid())cancelSharpOutput();return;}
        if(sharpCache_&&(sharpCache_->source!=displaySnapshot_||sharpCache_->scale!=scale||sharpCache_->hide!=hide||sharpCacheSession_!=outputSession_)){
            sharpCache_.reset();outSurface_->setSharpViewport({});
        }
        if(sharpJob_.valid()){
            if(sharpJobSource_!=displaySnapshot_||sharpJobScale_!=scale||sharpJobHide_!=hide||sharpJobSession_!=outputSession_)
                sharpCancel_->store(true,std::memory_order_relaxed);
            return;
        }
        const auto wanted=displaySnapshot_->viewportRange(displayPosition_,300);
        if(sharpCache_&&wanted.first>=sharpCache_->first&&wanted.second<=sharpCache_->last)return;
        // Avoid a tight loop retrying deterministic invalid/oversize jobs.
        if(sharpFailedSource_.lock()==displaySnapshot_&&sharpFailedScale_==scale&&sharpFailedHide_==hide&&
           sharpFailedSession_==outputSession_&&wanted==sharpFailedRange_)return;
        sharpJobSource_=displaySnapshot_;sharpJobScale_=scale;sharpJobHide_=hide;sharpJobSession_=outputSession_;
        sharpCancel_=std::make_shared<std::atomic_bool>(false);
        const auto source=displaySnapshot_;const auto pos=displayPosition_;const auto token=sharpCancel_;
        sharpFailedSource_=source;sharpFailedScale_=scale;sharpFailedHide_=hide;sharpFailedSession_=outputSession_;sharpFailedRange_=wanted;
        try{
            sharpJob_=std::async(std::launch::async,[source,pos,scale,hide,token]()->SharpViewportPtr{
                try{return prepareSharpViewport(source,pos,scale,hide,token.get());}catch(...){return {};}
            });
        }catch(...){sharpJobSource_.reset();} // Original coherent raster remains usable.
    }
    void refreshDisplay(){
        worker_.requestPriority(priorityAnchor());
        if(priorityView_&&priorityView_->generation==revision_){
            const double pos=targetPosition(*priorityView_);
            if(priorityView_->viewportReady(pos)){
                if(snapshot_!=priorityView_)adoptGeometry(priorityView_,pos);
                setDisplay(snapshot_,playback_.position());
                finishViewportHold();return;
            }
        }
        // snapshot_ may now be a partially rasterized but geometrically
        // complete revision. Never submit a missing viewport. Retain the
        // last exact pair on both windows until the worker catches up.
        if(snapshot_&&snapshot_->viewportReady(playback_.position())){
            setDisplay(snapshot_,playback_.position());finishViewportHold();return;
        }
        if(displaySnapshot_)beginViewportHold();
    }
    void publishLayout(std::optional<LayoutResult> result){
        if(result&&result->generation==revision_&&!result->cancelled){
            if(result->snapshot){
                auto next=std::move(result->snapshot);
                const double position=targetPosition(*next);
                if(!next->rasterComplete){layoutError_=QStringLiteral("incomplete final layout");return;}
                adoptGeometry(std::move(next),position);
                priorityView_.reset();finishViewportHold();setDisplay(snapshot_,playback_.position());
                layoutError_.clear();layoutMs_=result->milliseconds;changeMs_=changeClock_.nsecsElapsed()/1e6;
            }else {
                layoutError_=result->error;priorityView_.reset();finishViewportHold();
                // A failed superseding revision cannot roll the edit journal
                // or logical position back to an unrelated older document.
                // Retain the last coherent visual pair, and keep navigation
                // within ready rows of the last valid geometry.
                if(snapshot_&&snapshot_->viewportReady(playback_.position()))setDisplay(snapshot_,playback_.position());
            }
        }
    }
    void pollLayout(){
        worker_.requestPriority(priorityAnchor());
        if(auto view=worker_.takeViewport();view&&view->generation==revision_)priorityView_=std::move(view);
        publishLayout(worker_.poll());startLayout();
    }
    QString meterText(QQuickWindow *window,const std::shared_ptr<FrameMeter> &meter)const{
        if(!meterExposed(window))return QStringLiteral("미노출");
        const auto s=meter->read();
        if(!s.samples)return QStringLiteral("최근 프레임 콜백 측정 없음");
        const auto late=s.refreshKnown?QStringLiteral("%1/%2").arg(s.late).arg(s.samples):QStringLiteral("미측정");
        const auto rate=s.refreshKnown?QString::number(s.refreshHz,'f',1)+QStringLiteral(" Hz"):QStringLiteral("미확인");
        return QStringLiteral("%1 FPS (콜백) · p95 %2 ms · 최대 %3 ms · 지연 %4 (주사율 %5)").arg(s.fps,0,'f',1).arg(s.p95,0,'f',1).arg(s.max,0,'f',1).arg(late,rate);
    }
    static QString timingValue(double value){return value>=0?QString::number(value,'f',1)+QStringLiteral(" ms"):QStringLiteral("미측정");}
    QString sceneText(QQuickWindow *window,const std::shared_ptr<FrameMeter> &meter)const{
        if(!meterExposed(window))return QStringLiteral("미노출");
        const auto t=meter->timing(revision_);
        return QStringLiteral("장면 %1 / 프레임 콜백 %2").arg(timingValue(t.scene),timingValue(t.callback));
    }
    static QString readingDuration(const std::optional<double> &seconds,bool roundUp=false){
        if(!seconds||!std::isfinite(*seconds)||*seconds<0)return QStringLiteral("--:--:--");
        const double bounded=std::min(*seconds,359999999.0);
        const qint64 n=qint64(roundUp?std::ceil(bounded):std::floor(bounded));
        return QStringLiteral("%1:%2:%3").arg(n/3600,2,10,QLatin1Char('0')).arg((n/60)%60,2,10,QLatin1Char('0')).arg(n%60,2,10,QLatin1Char('0'));
    }
    bool historyDestination(const QString &path)const{
        if(historyDirectory_.isEmpty())return false;
        const auto root=QDir::cleanPath(QFileInfo(historyDirectory_).absoluteFilePath());
        const auto canonical=QFileInfo(root).canonicalFilePath();
        const auto inside=[&](const QString &dir){return !dir.isEmpty()&&(sameDestination(dir,path)||path.startsWith(dir+"/",Qt::CaseInsensitive));};
        return inside(root)||inside(canonical);
    }
    bool historyBusy()const{return historyJob_.valid()||!historyQueue_.empty();}
    bool historyDestructiveAllowed()const{
        return historyReady_&&!historyBusy()&&(!output_||!output_->isVisible())&&!nativeClosePending_&&!nativeModePending_&&!outputTransition_;
    }
    static HistoryResult runHistory(const QString &directory,const HistoryTask &task){
        HistoryResult result;
        if(directory.isEmpty()||QFileInfo(directory).isSymLink()||!QDir().mkpath(directory)||QFileInfo(directory).isSymLink()){
            result.error=QStringLiteral("재생 기록 저장 경로를 사용할 수 없습니다.");result.read.diagnostic=result.error;
            result.writeFailed=task.action==HistoryAction::Append;return result;
        }
        history::Store store(directory);QString why;
        if(task.action==HistoryAction::Append){
            // Retry at most once, with exactly the same record ID.
            if(!store.append(task.record,why)){
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
                if(!store.append(task.record,why)){result.error=why;result.writeFailed=true;}
            }
        }else if(task.action==HistoryAction::Erase&&!store.erase(task.expected,task.ids,why))result.error=why;
        result.read=store.read();
        if(!result.read.ok()&&result.error.isEmpty())result.error=result.read.diagnostic;
        return result;
    }
    void historyNotice(const QString &message){
        historyError_=message;
        if(historyButton_){
            historyButton_->setText(message.isEmpty()?QStringLiteral("재생 기록"):QStringLiteral("재생 기록 !"));
            historyButton_->setToolTip(message.isEmpty()?QStringLiteral("이전 재생 회차 조회 및 삭제 · 최근 500개"):message);
        }
    }
    void historyLaunch(){
        if(historyJob_.valid()||historyQueue_.empty())return;
        auto task=std::move(historyQueue_.front());historyQueue_.pop_front();
        const bool append=task.action==HistoryAction::Append;
        try{
            historyJob_=std::async(std::launch::async,[dir=historyDirectory_,task=std::move(task)]{return runHistory(dir,task);});
        }catch(...){historyNotice(append?QStringLiteral("재생 기록 저장 작업을 시작하지 못했습니다."):QStringLiteral("재생 기록 작업을 시작하지 못했습니다."));historyReady_=false;}
    }
    bool historyEnqueue(HistoryTask task){
        if(historyDirectory_.isEmpty())return false;
        if(historyQueue_.size()>=32){historyNotice(QStringLiteral("재생 기록 대기 한도 초과 · 일부 작업을 저장하지 못했습니다."));return false;}
        historyQueue_.push_back(std::move(task));historyLaunch();return true;
    }
    void historyPoll(bool wait=false){
        if(historyJob_.valid()&&(wait||historyJob_.wait_for(std::chrono::seconds(0))==std::future_status::ready)){
            try{
                auto result=historyJob_.get();historyReady_=result.read.ok();
                if(historyReady_)historyCatalog_=std::move(result.read.catalog);
                if(!result.error.isEmpty())historyNotice(QStringLiteral("재생 기록 처리 실패 · ")+result.error);
                // Preserve a prior write failure notice even after later reads.
                if(!historyClosing_&&historyDialog_&&historyDialog_->isVisible())renderHistory();
            }catch(...){historyReady_=false;historyNotice(QStringLiteral("재생 기록 작업 오류 · 기존 대본은 유지됩니다."));}
        }
        historyLaunch();
    }
    void drainHistory(){
        historyClosing_=true;
        while(historyBusy())historyPoll(true);
    }
    void historyObserve(){
        if(historyDirectory_.isEmpty()||historyClosing_)return;
        const auto round=playback_.readingRound();const auto &s=playback_.reading();
        if(s.started&&round!=historyRound_){
            historyRound_=round;historyCapture_=history::Capture{};
            if(!s.finished)historyCapture_.begin(playback_,activeFile_?activeFile_->path:recoveredHint_,QDateTime::currentDateTimeUtc());
        }
        if(s.finished&&historyCapture_.active())historyFinalize(history::Boundary::NaturalCompletion);
    }
    void historyFinalize(history::Boundary boundary){
        if(historyDirectory_.isEmpty()||!historyCapture_.active())return;
        const auto record=historyCapture_.finalize(playback_,boundary,QDateTime::currentDateTimeUtc());
        if(record){HistoryTask task;task.action=HistoryAction::Append;task.record=*record;historyEnqueue(std::move(task));}
    }
    static QString historyResultText(history::Result r){
        switch(r){case history::Result::Completed:return QStringLiteral("완주");
        case history::Result::Partial:return QStringLiteral("부분 회차");
        case history::Result::Abandoned:return QStringLiteral("중도 종료");}
        return {};
    }
    QSet<QString> checkedHistory()const{
        QSet<QString> ids;if(!historyTable_)return ids;
        for(int row=0;row<historyTable_->rowCount();++row){
            const auto *item=historyTable_->item(row,0);
            if(item&&item->checkState()==Qt::Checked)ids.insert(item->data(Qt::UserRole).toString());
        }
        return ids;
    }
    void historyControls(){
        if(!historyDialog_||!historyDialog_->isVisible())return;
        const bool allowed=historyDestructiveAllowed();historyLastAllowed_=allowed;historyLastBusy_=historyBusy();
        historyDelete_->setEnabled(allowed&&!checkedHistory().isEmpty());
        historyDeleteAll_->setEnabled(allowed&&!historyCatalog_.records.isEmpty());
        historyReload_->setEnabled(!historyBusy());
    }
    void renderHistory(){
        if(!historyTable_)return;
        const QSignalBlocker blocked(historyTable_);
        historyTable_->setRowCount(0);
        const auto filter=historyFilter_->text().trimmed();const int state=historyStatusFilter_->currentIndex();
        if(historyReady_)for(const auto &v:historyCatalog_.records){
            if(!v.name.contains(filter,Qt::CaseInsensitive)||(state>0&&state!=int(v.result())+1))continue;
            const int row=historyTable_->rowCount();historyTable_->insertRow(row);
            auto *selected=new QTableWidgetItem;selected->setFlags(Qt::ItemIsEnabled|Qt::ItemIsUserCheckable|Qt::ItemIsSelectable);
            selected->setCheckState(Qt::Unchecked);selected->setData(Qt::UserRole,v.id);historyTable_->setItem(row,0,selected);
            const QStringList values{v.name,v.startedAt.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"),
                readingDuration(v.initialEstimate,true),readingDuration(v.movingSeconds),readingDuration(v.elapsedSeconds),historyResultText(v.result())};
            for(int col=0;col<values.size();++col){
                auto *item=new QTableWidgetItem(values.at(col));item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsSelectable);
                item->setToolTip(values.at(col));historyTable_->setItem(row,col+1,item);
            }
        }
        QString info=historyReady_?QStringLiteral("전체 %1개 · 표시 %2개 · 최근 500개 보관").arg(historyCatalog_.records.size()).arg(historyTable_->rowCount()):QStringLiteral("재생 기록을 읽을 수 없거나 아직 불러오지 않았습니다.");
        if(!historyError_.isEmpty())info+=QStringLiteral("\n")+historyError_;
        historyInfo_->setText(info);historyControls();
    }
    void requestHistoryRead(){
        if(historyDirectory_.isEmpty()){historyNotice(QStringLiteral("재생 기록 저장 경로를 사용할 수 없습니다."));renderHistory();return;}
        HistoryTask task;historyEnqueue(std::move(task));historyControls();
    }
    void deleteHistory(bool all){
        if(!historyDestructiveAllowed())return;
        const auto expected=historyCatalog_;auto ids=checkedHistory();
        if(all){ids.clear();for(const auto &v:expected.records)ids.insert(v.id);}
        if(ids.isEmpty())return;
        QMessageBox confirm(historyDialog_);confirm.setObjectName("historyDeleteConfirm");confirm.setWindowTitle(QStringLiteral("재생 기록 삭제 확인"));
        confirm.setTextFormat(Qt::PlainText);confirm.setIcon(QMessageBox::Warning);
        confirm.setText(all?QStringLiteral("필터와 관계없이 모든 재생 기록 %1개를 삭제할까요?").arg(ids.size()):QStringLiteral("선택한 재생 기록 %1개를 삭제할까요?").arg(ids.size()));
        confirm.setInformativeText(QStringLiteral("원본 대본 및 현재 재생 회차는 변경하지 않습니다."));
        confirm.setStandardButtons(QMessageBox::Yes|QMessageBox::No);confirm.setDefaultButton(QMessageBox::No);confirm.setEscapeButton(QMessageBox::No);
        if(confirm.exec()!=QMessageBox::Yes||!historyDestructiveAllowed())return;
        HistoryTask task;task.action=HistoryAction::Erase;task.expected=expected;task.ids=ids;
        historyEnqueue(std::move(task));historyControls();
    }
    void showHistory(){
        if(!historyDialog_){
            historyDialog_=new QDialog(this);historyDialog_->setObjectName("historyDialog");historyDialog_->setWindowTitle(QStringLiteral("재생 기록"));historyDialog_->setModal(false);historyDialog_->resize(900,440);
            auto *layout=new QVBoxLayout(historyDialog_);auto *filters=new QHBoxLayout;layout->addLayout(filters);
            historyFilter_=new QLineEdit;historyFilter_->setObjectName("historyNameFilter");historyFilter_->setPlaceholderText(QStringLiteral("대본명 검색"));historyFilter_->setAccessibleName(QStringLiteral("대본명 검색"));filters->addWidget(historyFilter_,1);
            historyStatusFilter_=new QComboBox;historyStatusFilter_->setObjectName("historyStatusFilter");historyStatusFilter_->setAccessibleName(QStringLiteral("재생 상태 필터"));
            historyStatusFilter_->addItems({QStringLiteral("모든 상태"),QStringLiteral("완주"),QStringLiteral("부분 회차"),QStringLiteral("중도 종료")});filters->addWidget(historyStatusFilter_);
            historyReload_=new QPushButton(QStringLiteral("새로고침"));historyReload_->setObjectName("historyReload");filters->addWidget(historyReload_);
            historyTable_=new QTableWidget(0,7);historyTable_->setObjectName("historyTable");historyTable_->setAccessibleName(QStringLiteral("재생 기록 목록 · 첫 번째 열 선택"));historyTable_->setHorizontalHeaderLabels({QStringLiteral("선택"),QStringLiteral("대본명"),QStringLiteral("재생 시작"),QStringLiteral("전체 예상"),QStringLiteral("실제 재생"),QStringLiteral("전체 경과"),QStringLiteral("상태")});
            historyTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);historyTable_->setAlternatingRowColors(true);historyTable_->verticalHeader()->hide();
            historyTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);historyTable_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);layout->addWidget(historyTable_,1);
            historyInfo_=new QLabel;historyInfo_->setTextFormat(Qt::PlainText);historyInfo_->setWordWrap(true);layout->addWidget(historyInfo_);
            auto *actions=new QHBoxLayout;layout->addLayout(actions);
            historyDelete_=new QPushButton(QStringLiteral("선택 삭제"));historyDelete_->setObjectName("historyDeleteSelected");actions->addWidget(historyDelete_);
            historyDeleteAll_=new QPushButton(QStringLiteral("전체 삭제"));historyDeleteAll_->setObjectName("historyDeleteAll");actions->addWidget(historyDeleteAll_);
            actions->addStretch();auto *close=new QPushButton(QStringLiteral("닫기"));actions->addWidget(close);
            connect(close,&QPushButton::clicked,historyDialog_,&QDialog::close);
            connect(historyFilter_,&QLineEdit::textChanged,this,[this]{renderHistory();});
            connect(historyStatusFilter_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this]{renderHistory();});
            connect(historyTable_,&QTableWidget::itemChanged,this,[this]{historyControls();});
            connect(historyReload_,&QPushButton::clicked,this,[this]{requestHistoryRead();});
            connect(historyDelete_,&QPushButton::clicked,this,[this]{deleteHistory(false);});
            connect(historyDeleteAll_,&QPushButton::clicked,this,[this]{deleteHistory(true);});
        }
        historyDialog_->show();historyDialog_->raise();historyDialog_->activateWindow();
        renderHistory();requestHistoryRead();
    }
    void refreshReadingTimes(){
        if(!readingTimes_)return;
        const bool ready=snapshot_&&snapshot_->generation==revision_&&layoutError_.isEmpty()&&!editor_->document()->isEmpty();
        const auto estimates=ready?playback_.estimate():Playback::Estimate{};
        const auto &session=playback_.reading();
        QString state;
        if(!session.started)state=QStringLiteral("측정 대기");
        else if(session.finished)state=session.fullRun()?QStringLiteral("완주"):QStringLiteral("부분 회차 종료");
        else if(playback_.speed()==0)state=playback_.mode()==Playback::Mode::Paused?QStringLiteral("일시정지 · 속도 0"):QStringLiteral("재생 유지 · 속도 0");
        else if(playback_.mode()==Playback::Mode::Reverse)state=QStringLiteral("역재생");
        else if(playback_.mode()==Playback::Mode::Forward)state=QStringLiteral("정방향");
        else state=QStringLiteral("일시정지");
        if(session.started&&!session.fromStart)state+=QStringLiteral(" · 중간 시작");
        if(session.manual)state+=QStringLiteral(" · 수동 이동");
        if(session.changed)state+=QStringLiteral(" · 대본 변경");
        if(!ready)state+=QStringLiteral(" · 레이아웃 준비");
        const auto remainingTitle=estimates.reverse?QStringLiteral("처음까지"):QStringLiteral("남은 예상");
        if(readingTitles_[1]->text()!=remainingTitle){readingTitles_[1]->setText(remainingTitle);readingValues_[1]->setAccessibleName(remainingTitle);}
        const std::array<QString,4> values{readingDuration(estimates.total,true),readingDuration(estimates.remaining,true),
            readingDuration(session.movingSeconds),readingDuration(session.elapsedSeconds)};
        for(size_t i=0;i<values.size();++i)if(readingValues_[i]->text()!=values[i])readingValues_[i]->setText(values[i]);
        if(readingState_->text()!=state){readingState_->setText(state);readingState_->setToolTip(state);}
        const auto percent=QString::number(timeline_->value()/100)+QStringLiteral("%");
        if(progressLabel_->text()!=percent)progressLabel_->setText(percent);
    }
    void refreshStatus(){
        refreshReadingTimes();
        const auto label=!layoutError_.isEmpty()
            ?QStringLiteral("레이아웃 오류(기존 화면 유지): ")+layoutError_
            :QStringLiteral("레이아웃 %1/%2 %3 · 위치 %4/%5 · 긴 정지 %6").arg(snapshot_?snapshot_->generation:0).arg(revision_).arg(holdingViewport_?QStringLiteral("이동 영역 준비 중 · 정상 화면 유지"):(worker_.busy()?QStringLiteral("계산 중"):QStringLiteral("반영됨"))).arg(playback_.position(),0,'f',1).arg(playback_.end(),0,'f',1).arg(playback_.stalls());
        if(status_->text()!=label)status_->setText(label);
    }
    static QString stageText(const TickTiming::Stages &s){
        return QStringLiteral("재생 %1 / 레이아웃 %2 / 편집 추적 %3 / 화면 요청 %4 / UI %5 ms").arg(s[0],0,'f',1).arg(s[1],0,'f',1).arg(s[2],0,'f',1).arg(s[3],0,'f',1).arg(s[4],0,'f',1);
    }
    void refreshMetrics(){
        QString message=QStringLiteral("문서 복사 %1 ms · 계산 %2 ms · 변경→반영 %3 ms · 압축 캐시 %4 MiB · 재사용 문단 %5\n프리뷰: %6 | 송출: %7")
            .arg(captureMs_,0,'f',1).arg(layoutMs_,0,'f',1).arg(changeMs_,0,'f',1).arg(snapshot_?double(snapshot_->compressedBytes)/1048576:0,0,'f',1).arg(snapshot_?snapshot_->reusedBlocks:0).arg(meterText(previewWindow_,previewMeter_),meterText(output_.get(),outputMeter_));
        message+=QStringLiteral("\n투명 여백 제거 행: %1").arg(snapshot_?snapshot_->croppedRows:0);
        message+=QStringLiteral("\n병렬 배치 %1 · 최대 작업 %2개 / 배치 %3문단 · 위치 재계산 %4 · 텍스처 재사용 %5/%6").arg(snapshot_?snapshot_->parallelBatches:0).arg(snapshot_?snapshot_->parallelLanes:1).arg(snapshot_?snapshot_->parallelBatchBlocks:0).arg(snapshot_?snapshot_->geometryReuseBlocks:0).arg(preview_->reusedTextures()).arg(outSurface_?outSurface_->reusedTextures():0);
        message+=QStringLiteral("\n250ms 초과 타이머 간격: 재생 상태 %1회 / 정지 상태 %2회 · 최대 간격 %3 ms · 최대 GUI tick %4 ms")
            .arg(timing_.playingGaps).arg(timing_.pausedGaps).arg(timing_.maxGap,0,'f',1).arg(timing_.maxTick,0,'f',1);
        message+=QStringLiteral("\n구간별 최대: %1 · 서식 도구 %2 ms / 문서 복사 %3 ms")
            .arg(stageText(timing_.maxStage)).arg(timing_.maxToolbar,0,'f',1).arg(timing_.maxCapture,0,'f',1);
        if(timing_.lastLongGap>0)message+=QStringLiteral("\n마지막 긴 간격: %1 ms (%2) · 직전 tick: %3")
            .arg(timing_.lastLongGap,0,'f',1).arg(timing_.lastLongPlaying?QStringLiteral("재생"):QStringLiteral("정지"),stageText(timing_.lastLongPrevious));
        message+=QStringLiteral("\n현재 변경 #%1 · 최초 화면 요청 %2 · 영역 대기 %3회 / 최대 %4 ms")
            .arg(revision_).arg(timingValue(firstViewportMs_)).arg(viewportHolds_).arg(viewportHoldMs_,0,'f',1);
        message+=QStringLiteral("\n변경→프리뷰 %1 | 변경→송출 %2 (패널 표시 시점 아님)")
            .arg(sceneText(previewWindow_,previewMeter_),sceneText(output_.get(),outputMeter_));
        message+=QStringLiteral("\n공유 디코딩 캐시 %1 MiB · 준비 %2 ms · 준비 이미지 업로드 프리뷰/송출 %3/%4 · 직접 해제 %5/%6")
            .arg(displaySnapshot_?double(displaySnapshot_->preparedBytes)/1048576:0,0,'f',2).arg(displaySnapshot_?displaySnapshot_->preparationMs:0,0,'f',2)
            .arg(preview_->preparedUploads()).arg(outSurface_?outSurface_->preparedUploads():0).arg(preview_->fallbackUploads()).arg(outSurface_?outSurface_->fallbackUploads():0);
        message+=QStringLiteral("\n글자색 변경 줄 배치 재사용: %1문단").arg(snapshot_?snapshot_->planReuseBlocks:0);
        message+=QStringLiteral("\n송출 절전 방지 요청: %1 · 전원 상태 감시: %2 · 송출 중단 오류 %3회")
            .arg(powerLease_.active()?QStringLiteral("활성"):QStringLiteral("해제"),powerWatch_?QStringLiteral("등록됨"):QStringLiteral("미등록")).arg(outputFaultCount_);
        if(outSurface_&&output_&&output_->isVisible()){
            const int requested=displaySnapshot_?outputRasterScale(std::min(outSurface_->width()/displaySnapshot_->width,
                outSurface_->height()/displaySnapshot_->height),output_->devicePixelRatio()):1;
            message+=QStringLiteral("\n송출 고해상도: 요청 %1x · 적용 %2x · 고해상도 행 %3 · 캐시 %4 MiB")
                .arg(requested).arg(outSurface_->sharpScale()).arg(outSurface_->sharpRows()).arg(sharpCache_?double(sharpCache_->bytes)/1048576:0,0,'f',1);
        }
        if(metrics_->toPlainText()!=message){
            const int v=metrics_->verticalScrollBar()->value(),h=metrics_->horizontalScrollBar()->value();
            metrics_->setPlainText(message);
            metrics_->verticalScrollBar()->setValue(v);metrics_->horizontalScrollBar()->setValue(h);
        }
    }
    void tick(){
        const double dt=clock_.nsecsElapsed()/1e9;clock_.restart();
        const bool wasPlaying=playback_.mode()!=Playback::Mode::Paused;
        timing_.observeGap(dt*1000,wasPlaying);
        QElapsedTimer stage;stage.start();TickTiming::Stages stages{};
        auto measure=[&](size_t index){stages[index]=stage.nsecsElapsed()/1e6;stage.restart();};
        // Qt screen signals are the primary path. Low-frequency inventory
        // reconciliation also catches changed metadata without a signal.
        if(output_&&output_->isVisible()){
            screenAuditElapsed_+=dt;
            if(screenAuditElapsed_>=1.0){screenAuditElapsed_=0;refreshScreenInventory();}
        }else screenAuditElapsed_=0;
        playback_.advance(dt,!timeline_->isSliderDown());historyObserve();measure(0);
        updateMeterContext(previewWindow_,previewMeter_);updateMeterContext(output_.get(),outputMeter_);
        pollLayout();finishRecovery(false);historyPoll();measure(1);
        if(followEditorToggle_->isChecked()&&(wasPlaying||playback_.mode()!=Playback::Mode::Paused)){
            followElapsed_+=dt;if(followElapsed_>=.032){followElapsed_=0;syncEditorFromPreview(false);}
        }else followElapsed_=0;
        measure(2);
        refreshDisplay();refreshSharpOutput();
        measure(3);
        refreshControls();{QSignalBlocker b(timeline_);if(!timeline_->isSliderDown()){
            const int value=playback_.end()>0?int(10000*playback_.position()/playback_.end()):0;
            if(timeline_->value()!=value)timeline_->setValue(value);
        }}
        // Debug labels are not playback clocks. Reduce needless text layout/paint.
        statusElapsed_+=dt;metricsElapsed_+=dt;
        if(statusElapsed_>=.10||dt>.25){statusElapsed_=0;refreshStatus();}
        if(metricsElapsed_>=.25||dt>.25){metricsElapsed_=0;refreshMetrics();}
        measure(4);timing_.observeStages(stages);
    }
    TickTiming timing_;double statusElapsed_=.10,metricsElapsed_=.25;
    QString historyDirectory_,historyError_;
    history::Capture historyCapture_;unsigned long long historyRound_=0;
    std::deque<HistoryTask> historyQueue_;std::future<HistoryResult> historyJob_;
    history::Catalog historyCatalog_;bool historyReady_=false,historyClosing_=false,historyLastAllowed_=false,historyLastBusy_=false;
    QPushButton *historyButton_=nullptr,*historyDelete_=nullptr,*historyDeleteAll_=nullptr,*historyReload_=nullptr;
    QDialog *historyDialog_=nullptr;QTableWidget *historyTable_=nullptr;QLineEdit *historyFilter_=nullptr;
    QComboBox *historyStatusFilter_=nullptr;QLabel *historyInfo_=nullptr;
    QWidget *readingTimes_=nullptr;QLabel *readingState_=nullptr,*progressLabel_=nullptr;
    std::array<QLabel*,4> readingTitles_{},readingValues_{};
    QLabel *fileStatus_=nullptr,*recoveryStatus_=nullptr;std::optional<txt::FileStamp> activeFile_;QByteArray cleanDigest_;bool sourceProtected_=false;
    std::unique_ptr<txt::RecoveryStore> recovery_;QTimer recoveryTimer_;QString recoveryRoot_,recoveredHint_;
    quint64 recoveryRevision_=1,recoveryHandled_=0,recoveryWrites_=0;bool recoveryHasDraft_=false,recoveryCleanupPending_=false,recoveredDraft_=false;
    std::future<RecoveryJobResult> recoveryJob_;
    double recoveryCaptureMs_=0,recoveryEncodeMs_=0,recoveryIoMs_=0,recoveryTotalMs_=0;
    FavoriteColors favoriteColors_=defaultFavorites();std::array<QPushButton*,10> favoriteButtons_{};
    QColor background_=Qt::black;bool toolbarRefreshQueued_=false,visualHistorySignal_=false;
    QCheckBox *followEditorToggle_=nullptr;
    QWidget *findPanel_=nullptr;QLineEdit *findQuery_=nullptr,*findReplacement_=nullptr;QCheckBox *findCase_=nullptr,*findIgnoreBreaks_=nullptr;QLabel *findResult_=nullptr;QTimer findRefresh_;
    QSplitter *split_=nullptr;QWidget *editorPane_=nullptr,*previewPane_=nullptr;QButtonGroup *viewModes_=nullptr;QWidget *diagnostics_=nullptr;
    QList<int> splitSizes_;int workspaceMode_=0;
    bool showOutputMarkers_=false;
    QString presetPathOverride_,presetSettingsOverride_,presetImportOverride_,presetExportOverride_; // isolated integration fixtures only
    markers::JumpInput markerInput_;markers::Index markerIndex_;quint64 markerInputRevision_=0,markerIndexRevision_=0;
    bool markerOverflow_=false;qint64 markerOverflowUntil_=0;QElapsedTimer markerClock_;QTimer markerTimer_;QLabel *markerNotice_=nullptr;
    EditKeys editKeys_;QShortcut *findKey_=nullptr;
    OperatorKeys operatorKeys_;LineKeys lineKeys_;QLabel *keyHint_=nullptr;bool syncing_=false;int pendingFollow_=-1;double followElapsed_=0;
    EditorZoomView *editorView_=nullptr;ScriptEdit *editor_=nullptr;Surface *preview_=nullptr,*outSurface_=nullptr;QPushButton *play_=nullptr;QSpinBox *speed_=nullptr;QSlider *timeline_=nullptr;QLabel *status_=nullptr;QPlainTextEdit *metrics_=nullptr;QQuickWindow *previewWindow_=nullptr;
    QPushButton *monitorButton_=nullptr;QHash<QScreen*,quint64> screenTokens_;QSet<QScreen*> removedScreens_;quint64 nextScreenToken_=0;
    QVector<output::ScreenInfo> screenInventory_;output::Selection monitorChoice_;output::Resolution monitorResolution_;
    QPushButton *topmostButton_=nullptr;bool outputTopmost_=false;
    QPushButton *fullscreenButton_=nullptr,*gatherButton_=nullptr;QLabel *outputNotice_=nullptr;output::Selection outputTarget_;
    output::PowerLease powerLease_;std::unique_ptr<output::PowerWatch> powerWatch_;output::PowerState powerState_;
    quint64 powerInterruptEpoch_=0;
    std::optional<output::ScreenInfo> activeScreen_,pendingGatherScreen_;
    quint64 outputFaultCount_=0;double screenAuditElapsed_=0;
    QRect normalOutputBounds_;bool outputFullscreen_=false,outputTransition_=false,outputGathered_=false;
    bool nativeModePending_=false,nativeFullscreen_=false,nativeClosePending_=false;
    std::optional<output::Selection> pendingGather_;
    quint64 nativeModeSerial_=0,nativeModeCompletions_=0;
    quint64 outputSession_=0;std::unique_ptr<QQuickWindow> output_;SnapshotPtr snapshot_;Playback playback_;QElapsedTimer clock_;QTimer timer_;
    // Normal launches use geometry; the historical integration path
    // explicitly selects Classic before exercising both storage modes.
    txt::OutputSchema storageSchema_=txt::OutputSchema::Geometry;
    bool geometrySettingsOpen_=false;
    std::optional<output::Geometry> outputGeometry_;
    SnapshotPtr displaySnapshot_,priorityView_;double displayPosition_=0,firstViewportMs_=-1,viewportHoldMs_=0;
    int viewportHolds_=0;bool holdingViewport_=false;QElapsedTimer holdClock_;
    SharpViewportPtr sharpCache_;
    std::future<SharpViewportPtr> sharpJob_;
    std::shared_ptr<std::atomic_bool> sharpCancel_;
    SnapshotPtr sharpJobSource_;
    std::weak_ptr<const Snapshot> sharpFailedSource_;
    quint64 sharpJobSession_=0,sharpCacheSession_=0,sharpFailedSession_=0;
    int sharpJobScale_=1,sharpFailedScale_=1;
    bool sharpJobHide_=false,sharpFailedHide_=false;
    std::pair<int,int> sharpFailedRange_{-1,-1};
    AsyncLayout worker_;QVector<TextEdit> edits_;QElapsedTimer changeClock_;quint64 revision_=1;bool layoutDirty_=true,lead_=true,enter_=false,mirror_=false,mirrorY_=false;QString layoutError_;double captureMs_=0,layoutMs_=0,changeMs_=0;
    std::shared_ptr<FrameMeter> previewMeter_=std::make_shared<FrameMeter>(),outputMeter_=std::make_shared<FrameMeter>();
};

int Lab::integration(QTextStream &log){
    int checks=0;
    auto check=[&](bool ok,const char *name){log<<(ok?"PASS ":"FAIL ")<<name<<"\n";log.flush();if(!ok)throw std::runtime_error(name);++checks;};
    auto until=[&](const std::function<bool()> &fn,int ms=15000){
        QElapsedTimer elapsed;elapsed.start();
        do{QCoreApplication::processEvents(QEventLoop::AllEvents,10);if(fn())return true;QThread::msleep(5);}while(elapsed.elapsed()<ms);
        return false;
    };
    auto settled=[&]{return snapshot_&&snapshot_->rasterComplete&&snapshot_->generation==revision_&&!worker_.busy()&&!layoutDirty_&&layoutError_.isEmpty();};
    auto waitLayout=[&]{return until(settled,90000);};
    auto spin=[&](const char *name){return findChild<QDoubleSpinBox*>(QString::fromLatin1(name));};
    auto button=[&](const char *name){return findChild<QPushButton*>(QString::fromLatin1(name));};
    auto toggle=[&](const char *name){return findChild<QAbstractButton*>(QString::fromLatin1(name));};
    auto select=[&](int lo,int hi){QTextCursor c(editor_->document());c.setPosition(lo);c.setPosition(hi,QTextCursor::KeepAnchor);editor_->setTextCursor(c);refreshToolbar();};
    auto fmtAt=[&](int i){QTextCursor c(editor_->document());c.setPosition(i);c.setPosition(i+1,QTextCursor::KeepAnchor);return c.charFormat();};
    auto key=[&](QEvent::Type type,int k,Qt::KeyboardModifiers mods=Qt::NoModifier){
        QKeyEvent e(type,k,mods);return QCoreApplication::sendEvent(this,&e);
    };
    auto renderReady=[&]{
        return until([&]{return snapshot_&&preview_->renderedGeneration()==snapshot_->generation&&outSurface_&&outSurface_->renderedGeneration()==snapshot_->generation&&preview_->renderedRows()>0&&outSurface_->renderedRows()>0;});
    };
    auto visibleInk=[](const QImage &im){if(im.isNull())return false;int count=0;for(int y=0;y<im.height();y+=2)for(int x=0;x<im.width();x+=2){const auto c=im.pixelColor(x,y);if(c.red()>100&&c.green()>100&&c.blue()>100&&++count>30)return true;}return false;};
    // Compare actual output against the current snapshot's visible colored glyphs.
    // A white-only probe incorrectly rejects saturated red/blue text. Ignore the
    // lead line and letterbox, and require matching text at expected coordinates.
    struct PixelProbe {int expected=0,matched=0,actualBright=0,expectedWhite=0,actualWhite=0;bool ok()const{return expected>30&&matched>30&&double(matched)/expected>=.55;}};
    auto probe=[&](QQuickWindow *w,Surface *surface,double pos){
        PixelProbe result;
        if(!displaySnapshot_||!w||!surface||!w->isExposed())return result;
        const auto actual=w->grabWindow().convertToFormat(QImage::Format_RGB32);
        if(actual.isNull()||surface->width()<=0||surface->height()<=0)return result;
        const auto &snap=*displaySnapshot_;const auto rect=surface->canvasRect();
        const double sx=actual.width()/surface->width(),sy=actual.height()/surface->height();
        QImage expected(actual.size(),QImage::Format_RGB32);expected.fill(Qt::black);
        const double shift=snap.shiftAt(pos);
        {
            QPainter p(&expected);p.setRenderHint(QPainter::SmoothPixmapTransform,true);
            p.scale(sx,sy);p.translate(rect.left(),rect.top());p.scale(rect.width()/snap.width,rect.height()/snap.height);
            if(surface==outSurface_&&mirror_){p.translate(snap.width,0);p.scale(-1,1);}
            if(surface==outSurface_&&mirrorY_){p.translate(0,snap.height);p.scale(1,-1);}
            const QRectF safe=snap.input.outputGeometry?QRectF(snap.margin,snap.clipTop(),snap.width-snap.margin-snap.marginRight,snap.clipBottom()-snap.clipTop()):QRectF(0,0,snap.width,snap.height);
            p.setClipRect(safe);
            const auto range=snap.viewportRange(pos,0);
            for(int i=range.first;i<range.second;++i){
                const auto &row=snap.rows[i];if(row.raster.isEmpty())continue;
                auto img=row.image(snap.width,surface==outSurface_);if(!img.isNull())p.drawImage(QPointF(0,row.y+shift),img);
            }
        }
        const int left=std::max(0,int(std::ceil(rect.left()*sx))),right=std::min(actual.width(),int(std::floor(rect.right()*sx)));
        const int top=std::max(0,int(std::ceil(rect.top()*sy))),bottom=std::min(actual.height(),int(std::floor(rect.bottom()*sy)));
        const double leadRatio=snap.leadY()/snap.height;
        const double lead=(rect.top()+rect.height()*(surface==outSurface_&&mirrorY_?1-leadRatio:leadRatio))*sy;
        const double leadGuard=std::max(5.0,outputGeometry_?outputGeometry_->leadThicknessHalfPx/4.0*rect.height()/snap.height+2:5.0)*sy;
        for(int y=top;y<bottom;y+=2){
            if(std::abs(y-lead)<leadGuard)continue;
            const auto *ar=reinterpret_cast<const QRgb*>(actual.constScanLine(y));
            const auto *er=reinterpret_cast<const QRgb*>(expected.constScanLine(y));
            for(int x=left;x<right;x+=2){
                auto a=ar[x],e=er[x];
                const int eMax=std::max({qRed(e),qGreen(e),qBlue(e)}),aMax=std::max({qRed(a),qGreen(a),qBlue(a)});
                if(aMax>100)++result.actualBright;
                if(std::min({qRed(a),qGreen(a),qBlue(a)})>100)++result.actualWhite;
                if(eMax<=100)continue;
                ++result.expected;if(std::min({qRed(e),qGreen(e),qBlue(e)})>100)++result.expectedWhite;
                if(aMax>70&&std::abs(qRed(a)-qRed(e))<=85&&std::abs(qGreen(a)-qGreen(e))<=85&&std::abs(qBlue(a)-qBlue(e))<=85)++result.matched;
            }
        }
        return result;
    };
    auto requireOutputPixels=[&](const char *label){
        PixelProbe last;const bool ok=until([&]{if(!output_||!outSurface_||!output_->isExposed()||!snapshot_||outSurface_->renderedGeneration()!=snapshot_->generation||outSurface_->renderedRows()<=0)return false;last=probe(output_.get(),outSurface_,playback_.position());return last.ok();});
        log<<"PIXELS "<<label<<" expected="<<last.expected<<" matched="<<last.matched<<" expected_white="<<last.expectedWhite<<" actual_white="<<last.actualWhite<<" actual_bright="<<last.actualBright<<" pos="<<playback_.position()<<" generation="<<(snapshot_?snapshot_->generation:0)<<" exposed="<<(output_&&output_->isExposed())<<"\n";log.flush();
        return ok;
    };
    try{
        log<<"VERSION "<<QCoreApplication::applicationVersion()<<" QT "<<qVersion()<<" QPA "<<QGuiApplication::platformName()<<"\n";log.flush();
        check(QCoreApplication::applicationVersion()==QStringLiteral(PROMPTER_LAB_VERSION)&&QString::fromLatin1(qVersion())=="6.12.1","version and Qt runtime");
        check(waitLayout(),"initial asynchronous publication");
        check(split_->count()==2&&editorPane_->isVisible()&&previewPane_->isVisible()&&viewModes_->checkedId()==0&&!diagnostics_->isVisible(),"product shell starts in split mode with hidden diagnostics");
        auto *headerChrome=findChild<QWidget*>("productHeader");
        auto *formatChrome=findChild<QWidget*>("formatToolbar");
        auto *colorChrome=findChild<QWidget*>("colorActionToolbar");
        check(findChild<QWidget*>("editorPaneHeader")->isVisible()&&findChild<QWidget*>("previewPaneHeader")->isVisible()&&findChild<QWidget*>("transportBar")->isAncestorOf(play_)&&findChild<QWidget*>("seekBar")->isAncestorOf(timeline_),"A-R3 native workspace and transport grouping");
        check(headerChrome&&formatChrome&&colorChrome&&headerChrome->isVisible()&&formatChrome->isVisible()&&colorChrome->isVisible(),"A-R3 named native toolbar chrome");
        check(headerChrome->isAncestorOf(button("output"))&&headerChrome->isAncestorOf(button("productSettings"))&&formatChrome->isAncestorOf(findChild<QPushButton*>("bold"))&&formatChrome->isAncestorOf(findChild<QPushButton*>("italic"))&&formatChrome->isAncestorOf(button("alignCenter")),"A-R3 actual file output and typography groups");
        for(const auto *name:{"bold","italic","underline","strike","alignLeft","alignCenter","alignRight"}){
            auto *b=button(name);check(b&&b->isCheckable()&&!b->accessibleName().isEmpty(),"format button is independently checkable and accessible");
        }
        for(const auto *name:{"undoEdit","redoEdit","alignLeft","alignCenter","alignRight"}){
            auto *b=button(name);check(b&&b->text().isEmpty()&&!b->icon().isNull(),"direction and alignment use explicit painted icons");
        }
        check(button("undoEdit")->icon().pixmap(20,20).toImage()!=button("redoEdit")->icon().pixmap(20,20).toImage(),"undo and redo icons differ");
        log<<"UI_FORMAT_BUTTONS_PASS checkable=7 icons=5\n";log.flush();
        check(colorChrome->isAncestorOf(button("color"))&&colorChrome->isAncestorOf(button("shade"))&&colorChrome->isAncestorOf(button("clearShade"))&&colorChrome->isAncestorOf(button("background"))&&colorChrome->isAncestorOf(button("insertMarker")),"A-R3 color group retains all original functional controls");
        check(button("color")->isVisible()&&button("shade")->isVisible()&&button("clearShade")->isVisible()&&button("background")->isVisible()&&button("alignCenter")->accessibleName()==QStringLiteral("가운데 정렬")&&!button("output")->property("outputLive").toBool(),"A-R3 initial controls accessible and output idle");
        check(editorPane_->isAncestorOf(formatChrome)&&editorPane_->isAncestorOf(colorChrome)&&!previewPane_->isAncestorOf(formatChrome),"format controls confined to editor pane");
        const auto originalRevision=revision_;const auto originalText=editor_->toPlainText();
        split_->setSizes({420,620});const auto savedSizes=split_->sizes();
        button("viewMode1")->click();
        check(editorPane_->isVisible()&&!previewPane_->isVisible()&&viewModes_->checkedId()==1,"editor-only workspace hides preview");
        button("viewMode2")->click();
        check(!editorPane_->isVisible()&&previewPane_->isVisible()&&viewModes_->checkedId()==2&&!formatChrome->isVisible()&&!colorChrome->isVisible(),"preview-only workspace hides editor and its toolbars");
        button("viewMode0")->click();
        check(until([&]{return editorPane_->isVisible()&&previewPane_->isVisible()&&previewWindow_->isExposed();}),"split workspace restores exposed preview");
        check(revision_==originalRevision&&editor_->toPlainText()==originalText&&std::abs(split_->sizes().value(0)-savedSizes.value(0))<=8,"view switches preserve document and split ratio");
        button("output")->click();
        check(renderReady(),"both surfaces render current generation and textured rows");
        check(button("output")->property("outputLive").toBool()&&button("output")->text()==QStringLiteral("송출 종료"),"A-R3 real output state drives live button");
        const auto pinSession=outputSession_;const auto pinWindow=output_.get();const auto pinPosition=playback_.position();
        button("outputTopmost")->click();check(outputTopmost_&&nativeTopmostApplied()&&output_.get()==pinWindow&&outputSession_==pinSession&&playback_.position()==pinPosition,"native always-on-top without restarting output");
        QKeyEvent pinOff(QEvent::KeyPress,Qt::Key_F6,Qt::NoModifier);QCoreApplication::sendEvent(output_.get(),&pinOff);
        check(!outputTopmost_&&!nativeTopmostApplied()&&!button("outputTopmost")->isChecked()&&outputSession_==pinSession,"F6 toggles native output pin off");
        log<<"UI_EDITOR_TOOLBAR_PASS pane=1 preview_only=1\nOUTPUT_TOPMOST_PASS native=1 shortcut=1 same_session=1\n";log.flush();
        log<<"UI_CHROME_PASS groups=1 accessible=1 live=1\n";log.flush();
        log<<"GRAPHICS_API preview="<<int(previewWindow_->rendererInterface()->graphicsApi())<<" output="<<int(output_->rendererInterface()->graphicsApi())<<"\n";
        check(previewWindow_->rendererInterface()->graphicsApi()==QSGRendererInterface::Software&&output_->rendererInterface()->graphicsApi()==QSGRendererInterface::Software,"software scene graph backend");
        check(until([&]{return previewWindow_->isExposed()&&output_->isExposed()&&visibleInk(previewWindow_->grabWindow())&&visibleInk(output_->grabWindow());}),"both actual rendered images contain text pixels");
        auto *zoomControl=findChild<QComboBox*>("editorZoom");
        check(zoomControl&&editorView_->percent()==100&&zoomControl->currentData().toInt()==100,"editor zoom defaults to 100 percent");
        select(0,2);
        const auto beforeZoom=captureLayout(*editor_->document());
        const auto zoomSnapshot=snapshot_;const auto zoomRevision=revision_;const auto zoomPosition=playback_.position();
        const auto zoomDocument=editor_->document();const auto zoomText=editor_->toPlainText();
        const auto zoomUndo=zoomDocument->availableUndoSteps(),zoomRedo=zoomDocument->availableRedoSteps();
        const bool zoomModified=zoomDocument->isModified();
        const auto zoomPreview=previewWindow_->grabWindow(),zoomOutput=output_->grabWindow();
        zoomControl->setCurrentIndex(zoomControl->findData(150));
        check(until([&]{return editorView_->percent()==150&&std::abs(editorView_->transform().m11()-1.5)<1e-9;}),"editor 150 percent uses view transform");
        const auto scaledRect=editorView_->mapFromScene(editorView_->proxy()->mapToScene(QRectF(0,0,100,100))).boundingRect();
        check(std::abs(scaledRect.width()-151)<=2&&std::abs(scaledRect.height()-151)<=2,"editor coordinate transform scales in both axes");
        check(std::abs(editor_->width()*1.5-editorView_->viewport()->width())<=3,"editor logical width tracks available scaled viewport");
        const auto afterZoom=captureLayout(*editor_->document());
        bool formatSame=beforeZoom.font==afterZoom.font&&beforeZoom.blocks.size()==afterZoom.blocks.size();
        for(qsizetype i=0;formatSame&&i<beforeZoom.blocks.size();++i)formatSame=beforeZoom.blocks[i].offset==afterZoom.blocks[i].offset&&beforeZoom.blocks[i].sameContent(afterZoom.blocks[i]);
        check(formatSame&&editor_->document()==zoomDocument&&editor_->toPlainText()==zoomText&&zoomDocument->availableUndoSteps()==zoomUndo&&zoomDocument->availableRedoSteps()==zoomRedo&&zoomDocument->isModified()==zoomModified,"zoom preserves document identity exact formats and undo history");
        check(editor_->textCursor().selectionStart()==0&&editor_->textCursor().selectionEnd()==2&&revision_==zoomRevision&&snapshot_==zoomSnapshot&&playback_.position()==zoomPosition,"zoom preserves selection and reading position without engine revision");
        check(!zoomPreview.isNull()&&!zoomOutput.isNull()&&previewWindow_->grabWindow()==zoomPreview&&output_->grabWindow()==zoomOutput,"zoom leaves both rendered canvases pixel-identical");
        zoomControl->setCurrentIndex(zoomControl->findData(50));
        check(editorView_->percent()==50&&std::abs(editorView_->transform().m11()-.5)<1e-9,"editor 50 percent scale");
        zoomControl->setCurrentIndex(zoomControl->findData(200));
        check(editorView_->percent()==200&&std::abs(editorView_->transform().m11()-2)<1e-9,"editor 200 percent scale");
        zoomControl->setCurrentIndex(zoomControl->findData(100));
        check(editorView_->percent()==100&&revision_==zoomRevision&&zoomDocument->availableUndoSteps()==zoomUndo,"zoom restores 100 percent without history");
        select(0,0);
        auto rect=preview_->canvasRect();
        check(rect.width()>0&&std::abs(rect.width()/rect.height()-960.0/540)<.001,"preview canvas exact 16:9");
        // A near-16:9 container can have a real 0.5-3 pixel letterbox.
        // A pixel-sampling threshold is not a geometric aspect-ratio test.
        auto exactFit=[](const Surface &surface){
            const auto r=surface.canvasRect();const double w=surface.width(),h=surface.height();
            return w>0&&h>0&&r.width()>0&&r.height()>0
                &&std::abs(r.width()/r.height()-960.0/540)<1e-8
                &&std::abs(r.center().x()-w/2)<1e-6&&std::abs(r.center().y()-h/2)<1e-6
                &&r.left()>=-1e-6&&r.top()>=-1e-6&&r.right()<=w+1e-6&&r.bottom()<=h+1e-6
                &&(std::abs(r.width()-w)<1e-6||std::abs(r.height()-h)<1e-6);
        };
        log<<"CANVAS_GEOMETRY item="<<preview_->width()<<"x"<<preview_->height()
            <<" window="<<previewWindow_->width()<<"x"<<previewWindow_->height()
            <<" rect="<<rect.x()<<","<<rect.y()<<","<<rect.width()<<","<<rect.height()<<"\n";log.flush();
        check(exactFit(*preview_),"live preview centered maximal 16:9 fit");
        // Deterministically exercise exact match, tiny nonzero horizontal
        // and vertical margins, and ordinary letterboxes independently of
        // font metrics, diagnostic label height, DPI and runner window size.
        Surface fitFixture;fitFixture.setSnapshot(displaySnapshot_);
        fitFixture.setSize(QSizeF(960,540));
        check(exactFit(fitFixture)&&std::abs(fitFixture.canvasRect().left())<1e-6&&std::abs(fitFixture.canvasRect().top())<1e-6,"preview exact aspect match has no margins");
        fitFixture.setSize(QSizeF(964,540));
        check(exactFit(fitFixture)&&std::abs(fitFixture.canvasRect().left()-2)<1e-6&&std::abs(fitFixture.canvasRect().top())<1e-6,"preview narrow horizontal margin is valid");
        fitFixture.setSize(QSizeF(960,544));
        check(exactFit(fitFixture)&&std::abs(fitFixture.canvasRect().top()-2)<1e-6&&std::abs(fitFixture.canvasRect().left())<1e-6,"preview narrow vertical margin is valid");
        fitFixture.setSize(QSizeF(1200,540));
        const bool wideFit=exactFit(fitFixture)&&std::abs(fitFixture.canvasRect().left()-120)<1e-6;
        fitFixture.setSize(QSizeF(960,720));
        check(wideFit&&exactFit(fitFixture)&&std::abs(fitFixture.canvasRect().top()-90)<1e-6,"preview large horizontal and vertical margins valid");
        // Preserve the real pixel assertion even if the live container has
        // subpixel margins: create a square item inside the existing window
        // for this integration check, then restore its actual size.
        const double square=std::min(previewWindow_->width(),previewWindow_->height());
        check(square>=40,"preview window large enough for actual letterbox pixel test");
        preview_->setSize(QSizeF(square,square));
        const bool letterboxPixels=until([&]{
            const auto r=preview_->canvasRect();
            if(!exactFit(*preview_)||std::abs(preview_->width()-square)>1e-6||std::abs(preview_->height()-square)>1e-6||r.top()<4)return false;
            const auto image=previewWindow_->grabWindow();
            if(image.isNull()||previewWindow_->width()<=0||previewWindow_->height()<=0)return false;
            const double sx=double(image.width())/previewWindow_->width(),sy=double(image.height())/previewWindow_->height();
            // Sample well within the top letterbox and left interior margin,
            // away from text, lead line and fractional clip edges.
            const QPoint outside(int(r.center().x()*sx),int(r.top()*.5*sy));
            const QPoint inside(int((r.left()+r.width()*.02)*sx),int((r.top()+r.height()*.02)*sy));
            if(!image.rect().contains(outside)||!image.rect().contains(inside))return false;
            const auto a=image.pixelColor(outside),b=image.pixelColor(inside);
            return a.red()>15&&a.green()>15&&a.blue()>15&&b.red()<10&&b.green()<10&&b.blue()<10;
        });
        preview_->setSize(QSizeF(previewWindow_->width(),previewWindow_->height()));
        check(letterboxPixels,"preview actual letterbox pixels distinct from black canvas");
        check(exactFit(*preview_),"preview live geometry restored after letterbox fixture");
        rect=preview_->canvasRect();
        const QSizeF previewBefore(preview_->width(),preview_->height());
        bool diagnosticSeen=false,diagnosticPreviewUnchanged=false;
        QTimer::singleShot(0,this,[&]{
            auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            auto *nav=d?d->findChild<QListWidget*>("settingsNavigation"):nullptr;
            diagnosticSeen=d&&d->objectName()=="productSettingsDialog"&&nav&&nav->currentRow()==4&&d->isAncestorOf(diagnostics_)&&
                until([&]{return diagnostics_->isVisible()&&metrics_->height()==84&&metrics_->isReadOnly()&&metrics_->verticalScrollBar()->maximum()>0;});
            diagnosticPreviewUnchanged=QSizeF(preview_->width(),preview_->height())==previewBefore;
            if(d)d->reject();
        });
        button("showDiagnostics")->click();
        check(diagnosticSeen,"diagnostic viewport stays fixed and scrolls full metrics inside advanced settings");
        check(diagnosticPreviewUnchanged,"diagnostics detached from preview geometry");
        activateWindow();setFocus();
        check(until([&]{return !diagnostics_->isVisible()&&previewWindow_->isExposed();}),"diagnostic window closes without hiding preview");
        log<<"METRIC diagnostic_height="<<metrics_->height()<<" preview_width="<<preview_->width()<<" preview_height="<<preview_->height()<<"\n";log.flush();
        toggle("enter")->setChecked(true);
        check(until([&]{return preview_->renderedMarks()>0&&outSurface_->renderedMarks()==0;}),"Enter overlay preview only");
        toggle("enter")->setChecked(false);
        check(until([&]{return preview_->renderedMarks()==0;}),"Enter overlay removed");
        select(0,3);spin("spacing")->setValue(5);
        findChild<QSpinBox*>("size")->setValue(64);toggle("bold")->setChecked(true);
        QTextCharFormat red;red.setForeground(QColor(Qt::red));applyCharacter(*editor_->document(),editor_->textCursor(),red);
        check(fmtAt(0).fontLetterSpacing()==5&&fmtAt(4).fontLetterSpacing()!=5&&fmtAt(0).intProperty(QTextFormat::FontPixelSize)==64&&fmtAt(4).intProperty(QTextFormat::FontPixelSize)!=64&&fmtAt(0).foreground().color()==QColor(Qt::red),"selected character spacing size weight color");
        check(waitLayout()&&renderReady(),"selected formatting reaches both renderers");
        const auto beforeCursorRevision=revision_;select(1,1);
        check(spin("spacing")->value()==5&&findChild<QSpinBox*>("size")->value()==64&&toggle("bold")->isChecked()&&button("color")->text().contains("#FF0000"),"toolbar displays actual selected character settings");
        select(5,5);
        check(spin("spacing")->value()!=5&&findChild<QSpinBox*>("size")->value()!=64&&!toggle("bold")->isChecked(),"toolbar switches to unformatted character settings");
        // Exercise the actual queued selection/cursor signal path (no helper refresh).
        auto *mixedNotice=findChild<QLabel*>("mixedFormat");
        QTextCursor mixedCursor(editor_->document());mixedCursor.setPosition(0);mixedCursor.setPosition(5,QTextCursor::KeepAnchor);
        editor_->setTextCursor(mixedCursor);
        check(until([&]{return mixedNotice->text().startsWith(QStringLiteral("혼합 서식:"))&&spin("spacing")->value()==5;}),"queued mixed selection labeled with first character values");
        const auto mixedText=mixedNotice->text();
        check(mixedText.contains(QStringLiteral("글자 크기"))&&mixedText.contains(QStringLiteral("자간"))&&mixedText.contains(QStringLiteral("굵기"))&&mixedText.contains(QStringLiteral("글자색"))&&!mixedText.contains(QStringLiteral("행간"))&&!mixedText.contains(QStringLiteral("글자 음영")),"mixed notice names only differing attributes");
        check(mixedNotice->isVisibleTo(this)&&mixedNotice->width()>=editorPane_->width()-2&&mixedNotice->height()>=mixedNotice->heightForWidth(mixedNotice->width()),"mixed notice full-width visible without clipping");
        mixedCursor.setPosition(5);mixedCursor.setPosition(0,QTextCursor::KeepAnchor);editor_->setTextCursor(mixedCursor);
        check(until([&]{return mixedNotice->text()==mixedText&&spin("spacing")->value()==5;}),"reverse selection retains same mixed fields");
        mixedCursor.setPosition(0);mixedCursor.setPosition(2,QTextCursor::KeepAnchor);editor_->setTextCursor(mixedCursor);
        check(until([&]{return mixedNotice->text().startsWith(QStringLiteral("선택 영역: 동일 서식"));}),"uniform selection does not report mixed");
        mixedCursor.clearSelection();editor_->setTextCursor(mixedCursor);
        check(until([&]{return mixedNotice->text().startsWith(QStringLiteral("커서 위치의 서식"));}),"clearing selection clears mixed warning");
        check(revision_==beforeCursorRevision,"cursor and selection display never mutate document");
        select(0,0);spin("spacing")->setValue(2);
        check(fmtAt(0).fontLetterSpacing()==2&&fmtAt(4).fontLetterSpacing()==2&&fmtAt(0).foreground().color()==QColor(Qt::red)&&fmtAt(0).fontWeight()==QFont::Bold,"whole spacing overwrites only spacing");
        select(0,3);spin("row")->setValue(2);
        check(rowFactor(editor_->document()->begin())==2&&rowFactor(editor_->document()->begin().next())==DefaultRowFactor,"selected paragraph line height");
        select(1,1);check(spin("row")->value()==2,"toolbar reads selected paragraph spacing");
        const int nextParagraph=editor_->document()->begin().next().position()+1;select(nextParagraph,nextParagraph);check(spin("row")->value()==DefaultRowFactor,"toolbar reads next paragraph spacing");
        QTextCursor paragraphSelection(editor_->document());paragraphSelection.setPosition(5);paragraphSelection.setPosition(nextParagraph,QTextCursor::KeepAnchor);editor_->setTextCursor(paragraphSelection);
        check(until([&]{return mixedNotice->text().startsWith(QStringLiteral("혼합 서식: 행간\n"));}),"paragraph-only mixed spacing detected by queued selection");
        select(0,2);spin("blank")->setValue(.5);
        check(blankFactor(*editor_->document())==.5&&!findChild<QPushButton*>("blankSelect"),"blank control always global and individual button removed");
        check(waitLayout()&&renderReady(),"global blank and paragraph formatting published");
        auto blank=editor_->document()->begin().next().next();
        const auto otherBlank=blank.next().next();
        const double beforeBlank=snapshot_->rowHeightFor(blank.position()),beforeOther=snapshot_->rowHeightFor(otherBlank.position());
        select(blank.position(),blank.position()+1);spin("row")->setValue(2.5);
        check(waitLayout()&&renderReady()&&rowFactor(blank)==2.5&&snapshot_->rowHeightFor(blank.position())>beforeBlank&&snapshot_->rowHeightFor(otherBlank.position())==beforeOther,"individual blank adjusted only by selected paragraph row factor");
        select(0,2);spin("blank")->setValue(0);
        check(waitLayout()&&snapshot_->rowHeightFor(blank.position())==0&&snapshot_->rowHeightFor(otherBlank.position())==0,"zero global blank factor applies to all blank lines");
        spin("blank")->setValue(.5);select(0,0);
        check(waitLayout()&&renderReady(),"global blank restored");
        playback_.reset();speed_->setValue(10);play_->click();
        check(until([&]{return playback_.position()>15;},5000),"forward playback via button");
        speed_->setValue(20);check(playback_.mode()==Playback::Mode::Forward,"positive speed retains playback");
        auto before=playback_.position();
        QTextCursor edit(editor_->document());edit.movePosition(QTextCursor::End);edit.insertText(QStringLiteral("\n실시간 수정"));
        check(waitLayout()&&renderReady()&&playback_.position()>=before&&playback_.mode()==Playback::Mode::Forward,"live edit while playing publishes without rewind");
        speed_->setValue(0);before=playback_.position();until([]{return false;},100);
        check(playback_.mode()==Playback::Mode::Forward&&playback_.position()==before&&playback_.velocity()==0&&play_->text()==QStringLiteral("정지"),"zero holds active playback and position");
        const auto holdRound=playback_.readingRound();const auto holdMoving=playback_.reading().movingSeconds;const auto holdElapsed=playback_.reading().elapsedSeconds;
        until([]{return false;},100);
        check(playback_.position()==before&&playback_.readingRound()==holdRound&&playback_.reading().movingSeconds==holdMoving&&playback_.reading().elapsedSeconds>holdElapsed,"active zero counts only elapsed time in the same round");
        speed_->setValue(10);check(playback_.mode()==Playback::Mode::Forward&&playback_.readingRound()==holdRound,"speed input resumes active round without play");
        speed_->setValue(0);play_->click();speed_->setValue(10);
        check(playback_.mode()==Playback::Mode::Paused&&play_->text()==QStringLiteral("재생"),"explicit pause at zero prevents auto restart");
        speed_->setValue(0);
        // Deliver synthetic Qt key events to this application only.
        setFocus();QApplication::processEvents();
        // The window may not be active on hosted runners; exercise the same event filter with no editor focus.
        if(auto *f=QApplication::focusWidget())f->clearFocus();
        key(QEvent::KeyPress,Qt::Key_Left,reverseModifier()|Qt::KeypadModifier);
        check(playback_.mode()==Playback::Mode::Reverse&&playback_.speed()==-2&&speed_->value()==-2,"protected signed reverse key");
        key(QEvent::KeyPress,Qt::Key_Left,reverseModifier());
        QKeyEvent repeatReverse(QEvent::KeyPress,Qt::Key_Left,reverseModifier()|Qt::KeypadModifier,QString(),true,1);QCoreApplication::sendEvent(this,&repeatReverse);
        check(playback_.speed()==-6,"protected reverse magnitude increases");
        key(QEvent::KeyRelease,Qt::Key_Left);
        key(QEvent::KeyRelease,Qt::Key_Control);
        check(playback_.mode()==Playback::Mode::Reverse&&playback_.speed()==-6,"reverse persists after modifier release");
        check(until([&]{return playback_.position()<before;},3000),"signed reverse motion");
        playback_.seek(std::max(100.0,playback_.position()));
        key(QEvent::KeyPress,Qt::Key_Space);
        const double reversePaused=playback_.position();
        check(playback_.mode()==Playback::Mode::Paused&&playback_.speed()==-6&&speed_->value()==-6,"Space pauses reverse retaining negative speed");
        until([]{return false;},100);
        check(playback_.position()==reversePaused,"paused reverse position stable");
        key(QEvent::KeyPress,Qt::Key_Space);
        check(playback_.mode()==Playback::Mode::Reverse&&playback_.speed()==-6&&until([&]{return playback_.position()<reversePaused;},3000),"Space resumes same reverse speed");
        key(QEvent::KeyPress,Qt::Key_Left);check(playback_.speed()==-6,"ordinary left cannot deepen reverse");
        key(QEvent::KeyPress,Qt::Key_Right,Qt::KeypadModifier);check(playback_.speed()==-4,"ordinary right slows reverse");
        key(QEvent::KeyPress,Qt::Key_Right);key(QEvent::KeyPress,Qt::Key_Right);
        check(playback_.mode()==Playback::Mode::Reverse&&playback_.speed()==0&&playback_.velocity()==0,"right reaches exact zero without pausing active reverse");
        key(QEvent::KeyPress,Qt::Key_Right);check(playback_.mode()==Playback::Mode::Forward&&playback_.speed()==2,"right crosses zero to forward");
        playback_.pause();playback_.setSpeed(0);playback_.seek(100);key(QEvent::KeyPress,Qt::Key_Left,reverseModifier());
        QEvent deactivate(QEvent::WindowDeactivate);QCoreApplication::sendEvent(this,&deactivate);
        const double backgroundStart=playback_.position();
        check(playback_.mode()==Playback::Mode::Reverse&&playback_.speed()==-2&&until([&]{return playback_.position()<backgroundStart;},3000),"window deactivation leaves reverse running");
        key(QEvent::KeyPress,Qt::Key_Backspace);
        check(playback_.mode()==Playback::Mode::Paused&&playback_.speed()==0&&playback_.position()==0,"Backspace resets reverse safely");
        playback_.seek(0);const double target=snapshot_->step(0,1);
        key(QEvent::KeyPress,Qt::Key_Down,Qt::ShiftModifier);
        check(std::abs(playback_.position()-target)<.01,"protected visual row move");
        key(QEvent::KeyPress,Qt::Key_Up,Qt::ShiftModifier);
        check(playback_.position()==0,"protected previous row move");
        auto saved=snapshot_;quint64 rev=revision_;
        LayoutResult stale;stale.generation=rev-1;stale.snapshot=saved;publishLayout(stale);
        check(snapshot_==saved&&layoutError_.isEmpty(),"stale result ignored by real publication path");
        LayoutResult failure;failure.generation=rev;failure.error="integration simulated worker error";publishLayout(failure);
        check(snapshot_==saved&&!layoutError_.isEmpty()&&renderReady(),"injected worker failure retains displayed snapshot");
        // Real successive edits cancel superseded calculation and publish only latest.
        edit=QTextCursor(editor_->document());edit.movePosition(QTextCursor::End);edit.insertText(" A");startLayout();edit.insertText(" B");edit.insertText(" C");
        check(waitLayout()&&renderReady()&&snapshot_->input.blocks.back().text.endsWith(" A B C"),"rapid edits latest generation");
        // User regression: actual editor Enter event, paused bidirectional navigation, configurable row groups.
        editor_->setPlainText(QStringLiteral("중앙정렬\n두 번째 줄\n세 번째 줄"));
        applyAlignment(*editor_->document(),QTextCursor(editor_->document()),Qt::AlignHCenter);
        auto c=editor_->textCursor();c.movePosition(QTextCursor::End);editor_->setTextCursor(c);editorView_->focusEditor();
        for(int i=0;i<2;++i){QKeyEvent e(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);QCoreApplication::sendEvent(editor_,&e);}
        editor_->insertPlainText(QStringLiteral("새 문단"));
        check(editor_->document()->lastBlock().blockFormat().alignment().testFlag(Qt::AlignHCenter)&&editor_->document()->lastBlock().previous().blockFormat().alignment().testFlag(Qt::AlignHCenter),"two Enter preserve paragraph alignment");
        check(waitLayout()&&renderReady(),"consecutive Enter layout published");
        const auto insertedBlank=editor_->document()->lastBlock().previous();
        const int blankIndex=insertedBlank.blockNumber();
        check(insertedBlank.text().isEmpty()&&snapshot_->input.blocks[blankIndex].blankFactor==.5&&snapshot_->rowHeightFor(insertedBlank.position())>0,"new blank inherits document global factor after consecutive Enter");
        auto compare=buildLayout(captureLayout(*editor_->document()),999,960,540,60);
        check(std::abs(snapshot_->rowHeightFor(insertedBlank.position())-compare->rowHeightFor(insertedBlank.position()))<.01,"new blank matches fresh reference layout");
        followEditor(editor_->textCursor().position());
        check(std::abs(playback_.position()-snapshot_->positionFor(editor_->textCursor().position()))<.01,"paused caret maps to preview visual row");
        previewNavigate(-80);
        check(editor_->textCursor().position()==snapshot_->anchorAt(playback_.position()),"paused preview navigation maps back to editor");
        // Exercise the actual QQuickItem event handlers via window-local input events.
        playback_.seek(0);auto beforeWheel=playback_.position();auto centerPoint=preview_->canvasRect().center();
        QWheelEvent wheel(centerPoint,previewWindow_->mapToGlobal(centerPoint.toPoint()),QPoint(),QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(previewWindow_,&wheel);
        check(playback_.position()>beforeWheel,"paused preview wheel event");
        auto drag=[&]{
            auto send=[&](QEvent::Type type,QPointF local,Qt::MouseButton b,Qt::MouseButtons held){
                QMouseEvent e(type,local,local,previewWindow_->mapToGlobal(local.toPoint()),b,held,Qt::NoModifier);QCoreApplication::sendEvent(previewWindow_,&e);
            };
            send(QEvent::MouseButtonPress,centerPoint,Qt::LeftButton,Qt::LeftButton);
            send(QEvent::MouseMove,centerPoint-QPointF(0,30),Qt::NoButton,Qt::LeftButton);
            send(QEvent::MouseButtonRelease,centerPoint-QPointF(0,30),Qt::LeftButton,Qt::NoButton);
        };
        playback_.seek(0);drag();check(playback_.position()>0,"paused preview mouse drag");
        playback_.seek(0);playback_.setSpeed(10);playback_.toggle();beforeWheel=playback_.position();
        QWheelEvent wheelPlaying(centerPoint,previewWindow_->mapToGlobal(centerPoint.toPoint()),QPoint(),QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(previewWindow_,&wheelPlaying);
        check(playback_.position()==beforeWheel,"playing preview wheel locked");
        drag();check(playback_.position()==beforeWheel,"playing preview drag locked");
        playback_.pause();editor_->clearFocus();editorView_->clearFocus();setFocus();if(auto *f=QApplication::focusWidget())f->clearFocus();
        QString rowTest;for(int i=0;i<24;++i)rowTest+=QStringLiteral("시험 줄 %1\n").arg(i+1);
        editor_->setPlainText(rowTest);check(waitLayout()&&renderReady()&&snapshot_->rows.size()>15,"multirow shortcut fixture");
        lineKeys_=LineKeys{};check(lineKeys_.valid(),"two default line shortcut groups");
        auto bad=lineKeys_;bad.keys[1]=bad.keys[0];check(!bad.valid(),"duplicate line key rejected");
        bad=lineKeys_;bad.keys[0]=QKeySequence(Qt::Key_Backspace);check(!bad.valid(),"reset shortcut collision rejected");
        playback_.seek(0);double expected=0;for(int i=0;i<10;++i)expected=snapshot_->step(expected,1);
        key(QEvent::KeyPress,Qt::Key_Down,Qt::ShiftModifier|Qt::AltModifier);
        check(expected<snapshot_->end&&std::abs(playback_.position()-expected)<.01,"ten row shortcut without end clamp");
        lineKeys_.keys[3]=QKeySequence(Qt::CTRL|Qt::Key_Down);lineKeys_.counts[1]=2;check(lineKeys_.valid(),"custom key and count valid");
        playback_.seek(0);expected=snapshot_->step(snapshot_->step(0,1),1);
        key(QEvent::KeyPress,Qt::Key_Down,Qt::ControlModifier);check(std::abs(playback_.position()-expected)<.01,"custom key moves configured rows");
        key(QEvent::KeyPress,Qt::Key_Backspace);check(playback_.position()==0&&playback_.mode()==Playback::Mode::Paused,"Backspace reset");
        lineKeys_=LineKeys{};
        // Center a mid-document line, rather than merely ensuring it is visible.
        const int mid=12;playback_.seek(snapshot_->positionFor(snapshot_->input.blocks[mid].offset));syncEditorFromPreview();
        auto centered=[&]{QTextCursor c(editor_->document());c.setPosition(readOffset());return std::abs(editor_->cursorRect(c).center().y()-editor_->viewport()->height()/2)<=3;};
        check(centered(),"paused preview reading line centered in editor");
        select(0,2);const auto selection=editor_->textCursor();editor_->verticalScrollBar()->setValue(editor_->verticalScrollBar()->minimum());playback_.setSpeed(10);playback_.toggle();
        const int beforeFollow=editor_->verticalScrollBar()->value();
        check(until([&]{return centered()&&editor_->verticalScrollBar()->value()!=beforeFollow;},3000),"playing editor follows centered reading line");
        check(editor_->textCursor().anchor()==selection.anchor()&&editor_->textCursor().position()==selection.position(),"playing follow preserves editing selection");
        auto *follow=toggle("followEditor");
        check(follow&&follow->isChecked(),"editor follow enabled by default");
        const double togglePosition=playback_.position();
        follow->click();
        check(!follow->isChecked()&&playback_.mode()==Playback::Mode::Forward&&playback_.position()==togglePosition,"disable follow leaves playback unchanged");
        auto *editorBar=editor_->verticalScrollBar();
        editorBar->setValue(editorBar->minimum());
        const int manualScroll=editorBar->value();
        const double runningPosition=playback_.position();
        until([]{return false;},180);
        check(playback_.position()>runningPosition&&editorBar->value()==manualScroll,"follow off preserves manual editor scroll during playback");
        moveLines(1);
        check(editorBar->value()==manualScroll&&playback_.mode()==Playback::Mode::Forward,"follow off also guards explicit playing line navigation");
        check(editor_->textCursor().anchor()==selection.anchor()&&editor_->textCursor().position()==selection.position(),"follow off preserves editing selection");
        const double resumePosition=playback_.position();
        follow->click();
        check(follow->isChecked()&&playback_.position()==resumePosition&&playback_.mode()==Playback::Mode::Forward,"enable follow leaves playback unchanged");
        check(until([&]{return centered()&&editorBar->value()!=manualScroll;},3000),"follow on immediately resumes editor centering");
        check(editor_->textCursor().anchor()==selection.anchor()&&editor_->textCursor().position()==selection.position(),"follow reenable preserves editing selection");
        playback_.pause();follow->click();
        playback_.seek(snapshot_->positionFor(snapshot_->input.blocks[mid].offset));syncEditorFromPreview();
        check(!follow->isChecked()&&centered(),"paused synchronization remains active with playing follow off");
        follow->click();
        QString text;for(int i=0;text.size()<100000;++i)text+=QStringLiteral("%1 한글과 English 123 다양한 문장입니다. 송출 화면을 확인합니다.\n\n").arg(i);
        editor_->setPlainText(text);playback_.reset();
        check(waitLayout()&&renderReady()&&snapshot_->input.blocks.size()==editor_->document()->blockCount(),"100k document published to both surfaces");
        const auto actualPolicy=chooseRasterPolicy(int(snapshot_->input.blocks.size()),std::thread::hardware_concurrency());
        check(snapshot_->parallelLanes<=actualPolicy.lanes&&snapshot_->parallelLanes*std::max(1,snapshot_->parallelBatchBlocks)<=64,"live staged background respects adaptive lane and wave bounds");
        log<<"METRIC adaptive_live_lanes="<<snapshot_->parallelLanes<<" policy_lanes="<<actualPolicy.lanes<<" batch_blocks="<<snapshot_->parallelBatchBlocks<<"\n";log.flush();
        log<<"METRIC full_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" compressed="<<snapshot_->compressedBytes<<" indexed_rows="<<snapshot_->compactRows<<" raw_rows="<<snapshot_->rawRows<<" cropped_rows="<<snapshot_->croppedRows<<" parallel_batches="<<snapshot_->parallelBatches<<"\n";log.flush();
        auto large=snapshot_;const int block=100;const int anchor=large->input.blocks[block].offset;
        select(0,0);playback_.seek(large->positionFor(anchor));QTextCursor insert(editor_->document());insert.setPosition(0);insert.insertText("X");
        check(waitLayout()&&renderReady()&&snapshot_->reusedBlocks>=editor_->document()->blockCount()-2,"100k incremental reuse live");
        check(std::abs(playback_.position()-snapshot_->positionFor(anchor+1))<.01,"logical reading position after insertion");
        log<<"METRIC incremental_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" reused="<<snapshot_->reusedBlocks<<"\n";log.flush();
        const auto previewPreparedBefore=preview_->preparedUploads(),outputPreparedBefore=outSurface_->preparedUploads();
        select(0,0);spin("spacing")->setValue(3);
        auto earlyVisible=[&]{return displaySnapshot_&&displaySnapshot_->generation==revision_&&!displaySnapshot_->rasterComplete&&displaySnapshot_->viewportReady(displayPosition_);};
        check(until(earlyVisible,15000),"100k tracking viewport published before full raster completion");
        check(snapshot_==displaySnapshot_&&snapshot_->generation==revision_&&!snapshot_->rasterComplete&&playback_.end()==snapshot_->end&&edits_.isEmpty(),"early geometry is authoritative for timeline and edit journal");
        auto earlyPixels=[&]{return displaySnapshot_&&displaySnapshot_->generation==revision_&&preview_->renderedGeneration()==revision_&&outSurface_&&outSurface_->renderedGeneration()==revision_&&probe(previewWindow_,preview_,displayPosition_).ok()&&probe(output_.get(),outSurface_,displayPosition_).ok();};
        check(until(earlyPixels,15000),"100k tracking current viewport actual pixels on both surfaces");
        check(preview_->preparedUploads()>previewPreparedBefore&&outSurface_->preparedUploads()>outputPreparedBefore,"both scene graphs upload worker-prepared decoded images");
        log<<"METRIC priority_geometry_ms="<<displaySnapshot_->priorityGeometryMs<<" urgent_raster_ms="<<displaySnapshot_->priorityRasterMs<<" decode_ms="<<displaySnapshot_->preparationMs<<" decoded_bytes="<<displaySnapshot_->preparedBytes<<" preview_prepared="<<preview_->preparedUploads()-previewPreparedBefore<<" output_prepared="<<outSurface_->preparedUploads()-outputPreparedBefore<<" capture_ms="<<captureMs_<<"\n";log.flush();
        log<<"METRIC tracking_first_request_ms="<<firstViewportMs_<<" first_pixels_ms="<<changeClock_.nsecsElapsed()/1e6<<" complete_at_probe="<<displaySnapshot_->rasterComplete<<"\n";log.flush();
        check(waitLayout()&&renderReady()&&fmtAt(0).fontLetterSpacing()==3&&fmtAt(editor_->document()->characterCount()-4).fontLetterSpacing()==3,"100k whole style change published");
        log<<"METRIC whole_style_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" indexed_rows="<<snapshot_->compactRows<<" raw_rows="<<snapshot_->rawRows<<" cropped_rows="<<snapshot_->croppedRows<<" parallel_batches="<<snapshot_->parallelBatches<<"\n";
        playback_.reset();
        check(renderReady()&&requireOutputPixels("100k before close"),"100k actual colored glyphs before output close");
        select(0,0);auto spacingBefore=snapshot_;spin("row")->setValue(2.3);
        check(waitLayout()&&renderReady()&&snapshot_->geometryReuseBlocks>0&&snapshot_->reusedBlocks==editor_->document()->blockCount(),"100k row factor reuses all existing raster blocks");
        check(snapshot_->compressedBytes==spacingBefore->compressedBytes&&snapshot_->end!=spacingBefore->end,"geometry-only GUI update changes extent not raster data");
        check(preview_->reusedTextures()>0&&outSurface_->reusedTextures()>0&&requireOutputPixels("geometry reused textures"),"both windows reuse exact textures with correct actual pixels");
        log<<"METRIC geometry_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" geometry_blocks="<<snapshot_->geometryReuseBlocks<<" preview_texture_reuse="<<preview_->reusedTextures()<<" output_texture_reuse="<<outSurface_->reusedTextures()<<"\n";
        spin("blank")->setValue(.7);
        check(waitLayout()&&renderReady()&&snapshot_->geometryReuseBlocks>0&&requireOutputPixels("global blank reuse"),"global blank change keeps correct rendered glyphs");
        spacingBefore.reset();
        // Exercise whole foreground replacement on the real editor and both
        // scene graphs before the existing large-document reopen checks.
        select(0,0);const QColor bulkColor("#28D9F2");QTextCharFormat bulkForeground;bulkForeground.setForeground(bulkColor);
        const auto oldColorGeneration=snapshot_->generation;
        applyCharacter(*editor_->document(),editor_->textCursor(),bulkForeground);
        check(until(earlyVisible,15000),"100k color viewport published before full raster completion");
        check(until(earlyPixels,15000),"100k color current viewport actual pixels on both surfaces");
        log<<"METRIC foreground_plan_reused_blocks="<<displaySnapshot_->planReuseBlocks<<" geometry_ms="<<displaySnapshot_->priorityGeometryMs<<" raster_ms="<<displaySnapshot_->priorityRasterMs<<"\n";log.flush();
        log<<"METRIC color_first_request_ms="<<firstViewportMs_<<" first_pixels_ms="<<changeClock_.nsecsElapsed()/1e6<<" complete_at_probe="<<displaySnapshot_->rasterComplete<<"\n";log.flush();
        // Seek to an unready distant region. The controller must either
        // display a ready new pair or retain exactly the last coherent pair.
        auto beforeSeek=displaySnapshot_;const double beforeSeekPos=displayPosition_;
        timeline_->setValue(8700);
        check(snapshot_->generation==revision_&&std::abs(playback_.position()-snapshot_->end*.87)<.01,"distant seek uses current geometry extent");
        check(displaySnapshot_&&displaySnapshot_->viewportReady(displayPosition_)&&
            (displaySnapshot_->viewportReady(targetPosition(*displaySnapshot_))|| (displaySnapshot_==beforeSeek&&displayPosition_==beforeSeekPos)),
            "distant seek never submits missing viewport pixels");
        check(until([&]{return displaySnapshot_&&displaySnapshot_->generation==revision_&&displaySnapshot_->viewportReady(displayPosition_)&&std::abs(displayPosition_-targetPosition(*displaySnapshot_))<.01&&earlyPixels();},15000),"distant seek reaches latest coherent pixels");
        log<<"METRIC priority_seek_holds="<<viewportHolds_<<" max_hold_ms="<<viewportHoldMs_<<"\n";log.flush();
        playback_.reset();refreshDisplay();
        check(waitLayout()&&renderReady()&&snapshot_->generation>oldColorGeneration&&fmtAt(0).foreground().color()==bulkColor&&fmtAt(editor_->document()->characterCount()-4).foreground().color()==bulkColor,"100k whole foreground published to both surfaces");
        log<<"METRIC color_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" parallel_batches="<<snapshot_->parallelBatches<<"\n";log.flush();
        check(requireOutputPixels("100k whole foreground")&&until([&]{return probe(previewWindow_,preview_,playback_.position()).ok();}),"100k whole foreground actual pixels on both surfaces");
        for(int i=0;i<5;++i){
            const auto session=outputSession_;
            output_->close();QCoreApplication::processEvents();
            button("output")->click();outSurface_->update();
            check(outputSession_==session+1,"output reopen creates fresh native window");
            check(renderReady()&&until([&]{return output_->isVisible()&&output_->isExposed()&&outSurface_->renderSerial()>0;}),"output reopen new exposed render");
            check(requireOutputPixels("reopened 100k"),"output close and reopen with matching actual glyph pixels");
        }
        // Start a new large revision and exercise controls while the actual
        // background job is still active, not just after a completed layout.
        select(0,0);spin("spacing")->setValue(4);
        check(until(earlyVisible,15000)&&worker_.busy(),"navigation stress begins with live partial raster job");
        const auto partialSession=outputSession_;const auto partialGeneration=revision_;
        output_->close();button("output")->click();
        check(outputSession_==partialSession+1&&displaySnapshot_&&displaySnapshot_->generation==partialGeneration&&displaySnapshot_->viewportReady(displayPosition_),"reopen during staged work receives coherent current pair");
        check(until(earlyPixels,15000),"reopened staged output and preview show matching actual pixels");
        timeline_->setValue(6400);
        check(until([&]{return displaySnapshot_&&displaySnapshot_->generation==revision_&&displaySnapshot_->viewportReady(displayPosition_)&&std::abs(displayPosition_-playback_.position())<.01;},15000),"staged timeline seek reaches current geometry");
        playback_.pause();playback_.setSpeed(0);const double reverseStart=playback_.position();
        key(QEvent::KeyPress,Qt::Key_Left,reverseModifier());key(QEvent::KeyRelease,Qt::Key_Left,reverseModifier());
        check(until([&]{return playback_.mode()==Playback::Mode::Reverse&&playback_.position()<reverseStart&&displaySnapshot_&&displaySnapshot_->viewportReady(displayPosition_);},3000),"reverse during staged navigation retains a ready visual pair");
        playback_.pause();playback_.setSpeed(0);playback_.pause();
        check(until(earlyPixels,15000),"reverse settles at correct current pixels");
        // A fresh bulk job is superseded after early publication, followed by
        // consecutive color/spacing edits. Require latest revision and exact
        // current text/style, and no later obsolete publication.
        select(0,0);spin("spacing")->setValue(5);
        check(until(earlyVisible,15000)&&worker_.busy(),"rapid-edit stress begins with live partial raster job");
        const auto superseded=snapshot_;const auto supersededRevision=revision_;
        QTextCharFormat latestColor;latestColor.setForeground(QColor("#F1C249"));
        applyCharacter(*editor_->document(),editor_->textCursor(),latestColor);
        spin("spacing")->setValue(6);
        spin("spacing")->setValue(7);
        const auto latestRevision=revision_;
        LayoutResult obsolete;obsolete.generation=supersededRevision;obsolete.snapshot=superseded;publishLayout(obsolete);
        check(latestRevision>supersededRevision&&snapshot_==superseded&&displaySnapshot_&&displaySnapshot_->viewportReady(displayPosition_),"superseded staged result cannot overwrite newer request");
        check(until([&]{return snapshot_&&snapshot_->generation==latestRevision&&displaySnapshot_&&displaySnapshot_->generation==latestRevision&&earlyPixels();},15000),"rapid whole changes publish latest coherent pixels");
        check(waitLayout()&&renderReady()&&snapshot_->generation==latestRevision&&fmtAt(0).fontLetterSpacing()==7&&fmtAt(editor_->document()->characterCount()-4).fontLetterSpacing()==7&&fmtAt(0).foreground().color()==QColor("#F1C249")&&fmtAt(editor_->document()->characterCount()-4).foreground().color()==QColor("#F1C249"),"rapid staged changes complete with latest color and spacing");
        playback_.reset();playback_.setSpeed(10);refreshDisplay();
        log<<"METRIC staged_latest_revision="<<latestRevision<<" first_request_ms="<<firstViewportMs_<<" preview_scene_ms="<<previewMeter_->timing(revision_).scene<<" output_scene_ms="<<outputMeter_->timing(revision_).scene<<" preview_callback_ms="<<previewMeter_->timing(revision_).callback<<" output_callback_ms="<<outputMeter_->timing(revision_).callback<<" full_ms="<<changeMs_<<" holds="<<viewportHolds_<<" max_hold_ms="<<viewportHoldMs_<<"\n";log.flush();
        editor_->setPlainText(QStringLiteral("색상 렌더링 검사 RED ONLY\n빨간색 글자만 표시\n세 번째 줄\n네 번째 줄"));
        QTextCharFormat onlyRed;onlyRed.setForeground(QColor(Qt::red));applyCharacter(*editor_->document(),QTextCursor(editor_->document()),onlyRed);
        playback_.reset();
        check(waitLayout()&&renderReady()&&requireOutputPixels("saturated red"),"saturated red glyphs render without white requirement");
        auto redProbe=probe(output_.get(),outSurface_,playback_.position());
        check(redProbe.expectedWhite==0&&redProbe.expected>30&&redProbe.actualWhite<=30&&redProbe.ok(),"red-only fixture excludes white pixels and matches glyphs");
        const auto redSession=outputSession_;output_->close();QCoreApplication::processEvents();button("output")->click();
        check(outputSession_==redSession+1&&renderReady()&&requireOutputPixels("reopened red"),"red text survives output reopen");
        toggle("mirrorY")->setChecked(true);check(requireOutputPixels("vertical flip"),"vertical flip actual glyph coordinates");
        toggle("mirror")->setChecked(true);check(requireOutputPixels("both flips"),"combined horizontal vertical flip actual glyph coordinates");
        toggle("mirrorY")->setChecked(false);check(requireOutputPixels("horizontal flip"),"horizontal flip remains independent");
        toggle("mirror")->setChecked(false);check(requireOutputPixels("unflipped"),"both flips restore original coordinates");
        // New character styles: actual UI actions, same selection contract, no changes to other text.
        select(0,4);for(const auto *name:{"italic","underline","strike"})if(!button(name)->isChecked())button(name)->click();
        QTextCharFormat highlight;highlight.setBackground(QColor("#20D040"));applyCharacter(*editor_->document(),editor_->textCursor(),highlight);
        check(waitLayout()&&renderReady(),"decorations and highlight publish to both surfaces");
        auto styled=fmtAt(0),plain=fmtAt(6);
        check(styled.fontItalic()&&styled.fontUnderline()&&styled.fontStrikeOut()&&styled.background().color()==QColor("#20D040")&&!plain.fontItalic()&&!plain.fontUnderline()&&!plain.fontStrikeOut()&&plain.background().style()==Qt::NoBrush,"new styles selected only");
        select(1,1);check(toggle("italic")->isChecked()&&toggle("underline")->isChecked()&&toggle("strike")->isChecked()&&button("shade")->text().contains("#20D040"),"toolbar shows decoration and shade at caret");
        QTextCursor decoSelection(editor_->document());decoSelection.setPosition(0);decoSelection.setPosition(7,QTextCursor::KeepAnchor);editor_->setTextCursor(decoSelection);
        check(until([&]{auto text=mixedNotice->text();return text.startsWith(QStringLiteral("혼합 서식:"))&&text.contains(QStringLiteral("기울임"))&&text.contains(QStringLiteral("밑줄"))&&text.contains(QStringLiteral("취소선"))&&text.contains(QStringLiteral("글자 음영"))&&!text.contains(QStringLiteral("글자색"));}),"mixed decorations and shade separately identified");
        select(7,7);check(!toggle("italic")->isChecked()&&!toggle("underline")->isChecked()&&!toggle("strike")->isChecked()&&button("shade")->text().contains(QStringLiteral("없음")),"toolbar shows no decoration and shade outside selection");
        // Check actual rendered highlight colors; not just document attributes.
        auto hasColor=[](const QImage &image,QColor target){int n=0;for(int y=0;y<image.height();y+=2)for(int x=0;x<image.width();x+=2){const auto p=image.pixelColor(x,y);if(std::abs(p.red()-target.red())<=8&&std::abs(p.green()-target.green())<=8&&std::abs(p.blue()-target.blue())<=8&&++n>30)return true;}return false;};
        playback_.seek(0);preview_->setPosition(0);outSurface_->setPosition(0);
        check(until([&]{return hasColor(previewWindow_->grabWindow(),QColor("#20D040"))&&hasColor(output_->grabWindow(),QColor("#20D040"));}),"actual highlight pixels in preview and output");
        select(0,4);button("clearShade")->click();
        check(waitLayout()&&renderReady()&&fmtAt(0).background().style()==Qt::NoBrush,"clear selected highlight");
        // Actual modal picker and toolbar swatches. Never change the live document while staging.
        {
            const auto savedFavorites=favoriteColors_;const auto savedColor=fmtAt(0).foreground().color();
            const auto savedOther=fmtAt(6).foreground().color();const auto savedCanvas=background_;
            auto dragSample=[](QDialog *dialog,QWidget *target){
                auto *sample=dialog->findChild<QWidget*>("colorSample");
                if(!sample||!target)return false;
                const QPoint start=sample->rect().center(),globalStart=sample->mapToGlobal(start);
                const QPoint globalEnd=target->mapToGlobal(target->rect().center()),end=sample->mapFromGlobal(globalEnd);
                QMouseEvent press(QEvent::MouseButtonPress,start,start,globalStart,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
                QMouseEvent move(QEvent::MouseMove,end,end,globalEnd,Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
                QMouseEvent release(QEvent::MouseButtonRelease,end,end,globalEnd,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
                QCoreApplication::sendEvent(sample,&press);QCoreApplication::sendEvent(sample,&move);QCoreApplication::sendEvent(sample,&release);
                return true;
            };
            auto slotsAre=[](QDialog *d,int count){
                if(d->findChild<QComboBox*>("favoriteSlot")||d->findChild<QPushButton*>("assignFavorite"))return false;
                for(int i=0;i<7;++i)if(bool(d->findChild<QPushButton*>(QString("pickerFavorite%1").arg(i)))!=(i<count))return false;
                return true;
            };
            select(0,4);const auto originalRev=revision_;bool staged=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d||d->objectName()!="productColorDialog")return;
                auto *hex=d->findChild<QLineEdit*>("colorHex");auto *apply=d->findChild<QPushButton*>("colorApply");
                hex->setText("#BAD");const bool invalid=!apply->isEnabled();
                auto *field=d->findChild<QWidget*>("colorField");const QPointF pt(field->width()*.7,field->height()*.4);
                QMouseEvent press(QEvent::MouseButtonPress,pt,pt,field->mapToGlobal(pt.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
                QCoreApplication::sendEvent(field,&press);const bool dragged=pickerHex(hex->text()).isValid();
                hex->setText("#1267AB");auto *slot=d->findChild<QPushButton*>("pickerFavorite0");
                const bool dropped=dragSample(d,slot)&&slot->toolTip().contains("#1267AB");
                staged=invalid&&dragged&&dropped&&revision_==originalRev&&favoriteColors_==savedFavorites&&fmtAt(0).foreground().color()==savedColor;
                d->findChild<QPushButton*>("colorCancel")->click();
            });
            button("color")->click();
            check(staged&&revision_==originalRev&&favoriteColors_==savedFavorites&&editor_->textCursor().selectionStart()==0&&editor_->textCursor().selectionEnd()==4,"color drag and favorite staging cancel preserve document and selection");
            bool slotsCorrect=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d||d->objectName()!="productColorDialog")return;
                auto *slot=d->findChild<QPushButton*>("pickerFavorite0");
                auto *hex=d->findChild<QLineEdit*>("colorHex");
                slotsCorrect=slotsAre(d,6);
                if(slot){
                    const auto was=slot->toolTip();
                    hex->setText("#BAD");dragSample(d,slot);slotsCorrect=slotsCorrect&&slot->toolTip()==was;
                    hex->setText("#1267AB");dragSample(d,d->findChild<QWidget*>("colorField"));
                    slotsCorrect=slotsCorrect&&slot->toolTip()==was&&dragSample(d,slot)&&slot->toolTip().contains("#1267AB");
                }
                d->findChild<QPushButton*>("colorApply")->click();
            });
            button("color")->click();
            check(slotsCorrect&&favoriteColors_[0]==QColor("#1267AB")&&fmtAt(0).foreground().color()==QColor("#1267AB")&&fmtAt(6).foreground().color()==savedOther&&background_==savedCanvas,"picker applies one selected foreground and staged favorite");
            editor_->undo();check(fmtAt(0).foreground().color()==savedColor&&favoriteColors_[0]==QColor("#1267AB"),"color undo preserves independent favorites");
            select(0,4);button("foregroundFavorite0")->click();check(fmtAt(0).foreground().color()==QColor("#1267AB")&&fmtAt(6).foreground().color()==savedOther,"favorite applies with one click to selection");editor_->undo();
            bool shadeSlots=false;
            QTimer::singleShot(0,this,[&]{auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d||d->objectName()!="productColorDialog")return;
                auto *slot=d->findChild<QPushButton*>("pickerFavorite3");d->findChild<QLineEdit*>("colorHex")->setText("#345678");
                shadeSlots=slotsAre(d,4)&&slot&&dragSample(d,slot)&&slot->toolTip().contains("#345678");d->findChild<QPushButton*>("colorApply")->click();});
            select(0,4);button("shade")->click();check(shadeSlots&&favoriteColors_[9]==QColor("#345678")&&favoriteColors_[0]==QColor("#1267AB")&&fmtAt(0).background().color()==QColor("#345678")&&fmtAt(0).foreground().color()==savedColor,"shade picker has four editable slots and changes shade only");
            select(0,4);button("clearShade")->click();check(fmtAt(0).background().style()==Qt::NoBrush&&fmtAt(0).foreground().color()==savedColor&&background_==savedCanvas&&button("clearShade")->accessibleName()==QStringLiteral("음영 없음"),"fixed no-shade button isolates shade");
            bool noBackgroundSlots=false;
            QTimer::singleShot(0,this,[&]{auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d||d->objectName()!="productColorDialog")return;
                noBackgroundSlots=slotsAre(d,0);d->findChild<QLineEdit*>("colorHex")->setText("#102030");d->findChild<QPushButton*>("colorApply")->click();});
            button("background")->click();check(noBackgroundSlots&&background_==QColor("#102030")&&fmtAt(0).foreground().color()==savedColor,"background picker has no favorites and applies globally");editor_->undo();check(background_==savedCanvas,"background picker undo");
            QTemporaryDir cfg;check(cfg.isValid(),"favorite preference sandbox");
            {QSettings settings(cfg.filePath("colors.ini"),QSettings::IniFormat);check(readFavorites(settings)==defaultFavorites()&&writeFavorites(settings,favoriteColors_),"favorite preferences default and persisted");}
            {QSettings settings(cfg.filePath("colors.ini"),QSettings::IniFormat);check(readFavorites(settings)==favoriteColors_,"favorite preferences reload exact");settings.setValue("ColorFavoritesV1/rgb",QStringList{"invalid"});settings.sync();check(readFavorites(settings)==defaultFavorites(),"invalid favorite preferences fall back safely");}
            favoriteColors_=savedFavorites;refreshFavoriteButtons();check(waitLayout()&&renderReady(),"picker changes and undo publish real layout");
            log<<"UI_COLOR_PICKER_PASS drag=1 favorite_drop=1 invalid_outside=1 hex=1 cancel=1 foreground=6 shade=4 fixed_none=1 background=1 undo=1 persistence=1\n";log.flush();
        }
        const auto bgRevision=revision_;const auto bgPosition=playback_.position();
        setPromptBackground(QColor("#224466"));
        check(revision_==bgRevision&&playback_.position()==bgPosition,"prompt background change does not rebuild or seek");
        auto canvasColor=[&](QQuickWindow *w,Surface *surface,QColor target){
            auto image=w->grabWindow();if(image.isNull()||surface->width()<=0||surface->height()<=0)return false;
            const auto rect=surface->canvasRect();const int x=int((rect.left()+rect.width()*.02)*image.width()/surface->width()),y=int((rect.top()+rect.height()*.04)*image.height()/surface->height());
            return image.valid(x,y)&&image.pixelColor(x,y)==target;
        };
        check(until([&]{return canvasColor(previewWindow_,preview_,QColor("#224466"))&&canvasColor(output_.get(),outSurface_,QColor("#224466"));}),"prompt background actual pixels in both canvases");
        setPromptBackground(Qt::black);
        check(until([&]{return canvasColor(previewWindow_,preview_,Qt::black)&&canvasColor(output_.get(),outSurface_,Qt::black);}),"prompt background restores black");
        const auto bgUndoRevision=revision_;const auto bgUndoPosition=playback_.position();
        button("undoEdit")->click();
        check(background_==QColor("#224466")&&revision_==bgUndoRevision&&playback_.position()==bgUndoPosition,"background undo does not rebuild or seek");
        check(until([&]{return canvasColor(previewWindow_,preview_,QColor("#224466"))&&canvasColor(output_.get(),outSurface_,QColor("#224466"));}),"background undo restores both actual canvases");
        button("redoEdit")->click();
        check(background_==QColor(Qt::black)&&revision_==bgUndoRevision&&playback_.position()==bgUndoPosition,"background redo does not rebuild or seek");
        check(until([&]{return canvasColor(previewWindow_,preview_,Qt::black)&&canvasColor(output_.get(),outSurface_,Qt::black);}),"background redo restores both actual canvases");
        // Use real slider mouse events, not a direct seek call.
        auto clickTimeline=[&](double fraction){
            const QPointF pt(timeline_->width()*fraction,timeline_->height()/2.0);
            QMouseEvent press(QEvent::MouseButtonPress,pt,pt,timeline_->mapToGlobal(pt.toPoint()),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QCoreApplication::sendEvent(timeline_,&press);
            QMouseEvent release(QEvent::MouseButtonRelease,pt,pt,timeline_->mapToGlobal(pt.toPoint()),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
            QCoreApplication::sendEvent(timeline_,&release);
        };
        playback_.reset();clickTimeline(.72);
        check(timeline_->value()>6500&&timeline_->value()<8000&&std::abs(playback_.position()/playback_.end()-timeline_->value()/10000.0)<.001&&playback_.mode()==Playback::Mode::Paused,"timeline track click seeks while paused");
        playback_.setSpeed(10);playback_.toggle();clickTimeline(.25);
        check(timeline_->value()>1800&&timeline_->value()<3200&&playback_.mode()==Playback::Mode::Forward&&std::abs(playback_.position()/playback_.end()-timeline_->value()/10000.0)<.001,"timeline track click seeks while playing");
        playback_.pause();playback_.reset();
        speed_->setValue(10);play_->click();until([]{return false;},400);
        auto pm=previewMeter_->read(),om=outputMeter_->read();
        log<<"METRIC preview_callbacks="<<pm.samples<<" output_callbacks="<<om.samples<<" preview_fps="<<pm.fps<<" output_fps="<<om.fps<<"\n";
        check(pm.samples>0&&om.samples>0,"frame callback samples present");
        check(timing_.maxGap>0&&timing_.maxTick>0&&timing_.maxCapture>0&&timing_.maxToolbar>0,"real GUI timing stages measured");
        button("copyMetrics")->click();const auto diagnostic=QApplication::clipboard()->text();
        check(diagnostic.contains(QStringLiteral("250ms 초과 타이머 간격"))&&diagnostic.contains(QStringLiteral("구간별 최대"))&&diagnostic.contains(QStringLiteral("재생 중 편집창 따라가기")),"copy diagnostics includes timing and follow state");
        check(diagnostic.contains(QStringLiteral("글자색 변경 줄 배치 재사용"))&&diagnostic.contains(QStringLiteral("공유 디코딩 캐시"))&&metrics_->height()==84,"complete new diagnostics copied from fixed viewport");
        check(!diagnostic.contains(editor_->toPlainText()),"diagnostics excludes script text");
        log<<"METRIC gui_max_gap_ms="<<timing_.maxGap<<" gui_max_tick_ms="<<timing_.maxTick<<" playing_gaps="<<timing_.playingGaps<<" paused_gaps="<<timing_.pausedGaps<<" max_toolbar_ms="<<timing_.maxToolbar<<" max_capture_ms="<<timing_.maxCapture<<"\n";
        playback_.pause();output_->close();
        editor_->setPlainText(QStringLiteral("가나다 ABC\nABC\n끝"));
        check(waitLayout(),"find fixture layout ready");
        select(0,0);button("showFind")->click();
        auto *query=findChild<QLineEdit*>("findQuery");auto *replacement=findChild<QLineEdit*>("findReplacement");
        query->setText(QStringLiteral("abc"));button("findNext")->click();
        check(findPanel_->isVisible()&&editor_->textCursor().selectionStart()==4&&selectedMatch(currentMatches())==0,"find case-insensitive first match");
        button("findNext")->click();check(editor_->textCursor().selectionStart()==8&&selectedMatch(currentMatches())==1,"find next match");
        button("findNext")->click();check(editor_->textCursor().selectionStart()==4,"find wraps forward");
        button("findPrevious")->click();check(editor_->textCursor().selectionStart()==8,"find wraps backward");
        query->setText(QStringLiteral("ABC\\nABC"));select(0,0);button("findNext")->click();
        check(editor_->textCursor().selectionStart()==4&&editor_->textCursor().selectionEnd()==11,"find across paragraph boundary");
        query->setText(QStringLiteral("ABC"));replacement->setText(QStringLiteral("가"));
        const auto oldFindText=editor_->toPlainText();button("replaceAll")->click();
        check(editor_->toPlainText()==QStringLiteral("가나다 가\n가\n끝")&&waitLayout(),"replace all publishes new document");
        editor_->undo();check(editor_->toPlainText()==oldFindText&&waitLayout(),"replace all one undo restores document");
        editor_->redo();check(editor_->toPlainText()==QStringLiteral("가나다 가\n가\n끝")&&waitLayout(),"replace all redo publishes again");
        query->setText(QStringLiteral("가"));replacement->setText(QStringLiteral("나"));select(0,0);
        button("replaceOne")->click();check(editor_->toPlainText()==QStringLiteral("가나다 가\n가\n끝")&&selectedMatch(currentMatches())==0,"replace one without selected match only navigates");
        button("replaceOne")->click();check(editor_->toPlainText()==QStringLiteral("나나다 가\n가\n끝"),"replace selected match only");
        editor_->setPlainText(QStringLiteral("여러\n분 여러분 여러 분 여\n러\n분"));
        check(waitLayout(),"cross-line find fixture layout ready");
        query->setText(QStringLiteral("여러분"));replacement->setText(QStringLiteral("참석자"));
        select(0,0);button("findNext")->click();
        check(findIgnoreBreaks_->isChecked()&&currentMatches().size()==3&&editor_->textCursor().selectionStart()==0&&editor_->textCursor().selectionEnd()==4,"default find bridges Enter and selects original span");
        const auto bridgedText=editor_->toPlainText();button("replaceOne")->click();
        check(editor_->toPlainText()==bridgedText&&findResult_->text().contains(QStringLiteral("변경 취소")),"implicit cross-line replace protects line break");
        button("replaceAll")->click();check(editor_->toPlainText()==bridgedText,"implicit cross-line batch rejects all changes");
        findIgnoreBreaks_->setChecked(false);check(currentMatches().size()==1,"exact option excludes split words");
        findIgnoreBreaks_->setChecked(true);query->setText(QStringLiteral("여러\\n분"));
        check(currentMatches().size()==1,"explicit newline remains exact");
        select(0,0);button("findNext")->click();button("replaceOne")->click();
        check(editor_->toPlainText()==QStringLiteral("참석자 여러분 여러 분 여\n러\n분")&&waitLayout(),"explicit newline replacement is intentional");
        editor_->undo();check(editor_->toPlainText()==bridgedText,"explicit newline replacement undo");
        button("closeFind")->click();check(!findPanel_->isVisible(),"find panel closes");
        editor_->setPlainText(QStringLiteral("서식 이력\n\n두 번째 문단"));
        editor_->document()->clearUndoRedoStacks();editor_->document()->setModified(false);
        select(0,0);check(waitLayout(),"undo history fixture ready");
        check(!button("undoEdit")->isEnabled()&&!button("redoEdit")->isEnabled(),"undo controls disabled on clean history");
        const auto oldFont=editor_->document()->defaultFont();
        const auto oldBlank=blankFactor(*editor_->document());
        const int oldSize=oldFont.pixelSize();
        const int newSize=oldSize==65?70:65;
        findChild<QSpinBox*>("size")->setValue(newSize);
        check(waitLayout()&&editor_->document()->defaultFont().pixelSize()==newSize&&button("undoEdit")->isEnabled(),"global font edit records native history");
        const auto newFont=editor_->document()->defaultFont();
        const double newBlank=oldBlank==.8?.9:.8;
        spin("blank")->setValue(newBlank);
        check(waitLayout()&&blankFactor(*editor_->document())==newBlank,"global blank setting publishes from edit block");
        button("undoEdit")->click();
        check(waitLayout()&&blankFactor(*editor_->document())==oldBlank&&spin("blank")->value()==oldBlank&&editor_->document()->defaultFont()==newFont,"blank undo restores setting and control only");
        button("undoEdit")->click();
        check(waitLayout()&&editor_->document()->defaultFont()==oldFont&&!button("undoEdit")->isEnabled()&&button("redoEdit")->isEnabled(),"global font undo restores default and all fragments in one step");
        button("redoEdit")->click();
        check(waitLayout()&&editor_->document()->defaultFont()==newFont&&blankFactor(*editor_->document())==oldBlank,"global font redo restores default before blank");
        button("redoEdit")->click();
        check(waitLayout()&&blankFactor(*editor_->document())==newBlank&&!button("redoEdit")->isEnabled(),"blank redo restores setting and control");
        button("undoEdit")->click();check(waitLayout(),"undo before branching");
        QTextCursor branch(editor_->document());branch.movePosition(QTextCursor::End);branch.insertText(QStringLiteral(" 추가"));
        check(waitLayout()&&!button("redoEdit")->isEnabled()&&blankFactor(*editor_->document())==oldBlank,"new edit discards redo including custom settings");
        editor_->setPlainText(QStringLiteral("앞뒤"));editor_->document()->clearUndoRedoStacks();select(1,1);
        auto *clip=new QMimeData;clip->setText(QStringLiteral("A\n\nB"));clip->setHtml(QStringLiteral("<p><span style='color:#ff0000;font-weight:700'>A</span></p><p></p><p>B</p>"));
        QApplication::clipboard()->setMimeData(clip);
        button("pastePlain")->click();
        check(editor_->toPlainText()==QStringLiteral("앞A\n\nB뒤")&&waitLayout(),"plain paste toolbar preserves text and blank paragraphs");
        button("undoEdit")->click();check(editor_->toPlainText()==QStringLiteral("앞뒤")&&waitLayout(),"plain paste one undo");
        select(1,1);clip=new QMimeData;clip->setText(QStringLiteral("XY"));clip->setHtml(QStringLiteral("<span style='color:#ff0000;font-weight:700'>X</span><span style='color:#00ff00;font-style:italic'>Y</span>"));QApplication::clipboard()->setMimeData(clip);
        button("pasteRich")->click();
        check(editor_->toPlainText()==QStringLiteral("앞XY뒤")&&fmtAt(1).foreground().color()==QColor("#ff0000")&&fmtAt(1).fontWeight()==QFont::Bold&&fmtAt(2).foreground().color()==QColor("#00ff00")&&fmtAt(2).fontItalic()&&waitLayout(),"rich paste toolbar preserves supported distinct character formats");
        button("undoEdit")->click();check(editor_->toPlainText()==QStringLiteral("앞뒤")&&waitLayout(),"rich paste one undo");
        button("redoEdit")->click();check(editor_->toPlainText()==QStringLiteral("앞XY뒤")&&waitLayout(),"rich paste redo");
        editor_->document()->clearUndoRedoStacks();const auto mixedBg=background_;
        setPromptBackground(QColor("#123456"));
        QTextCursor afterBackground(editor_->document());afterBackground.movePosition(QTextCursor::End);afterBackground.insertText("Z");
        check(waitLayout()&&editor_->toPlainText()==QStringLiteral("앞XY뒤Z"),"ordinary edit after background still publishes");
        button("undoEdit")->click();check(waitLayout()&&editor_->toPlainText()==QStringLiteral("앞XY뒤")&&background_==QColor("#123456"),"text undo leaves prior background command");
        const auto beforeBackgroundUndo=revision_;button("undoEdit")->click();
        check(background_==mixedBg&&revision_==beforeBackgroundUndo&&!button("undoEdit")->isEnabled(),"interleaved background undo preserves layout and order");
        editor_->setPlainText(QStringLiteral("앞뒤"));editor_->document()->clearUndoRedoStacks();select(1,1);
        check(waitLayout(),"IME zoom fixture ready");
        zoomControl->setCurrentIndex(zoomControl->findData(150));
        activateWindow();raise();editorView_->focusEditor();
        check(until([&]{return editorView_->editingFocus();}),"zoomed editor receives keyboard focus");
        const auto imeText=editor_->toPlainText();const auto imeMode=playback_.mode();
        // Synthetic Qt input method events exercise the proxy delivery path;
        // real Windows/macOS Korean candidate windows still need physical tests.
        QInputMethodEvent preedit(QStringLiteral("한"),{});
        QCoreApplication::sendEvent(editorView_,&preedit);
        check(editor_->toPlainText()==imeText,"IME preedit does not alter committed text");
        QInputMethodEvent commit;commit.setCommitString(QStringLiteral("한글"));
        QCoreApplication::sendEvent(editorView_,&commit);
        check(editor_->toPlainText()==QStringLiteral("앞한글뒤")&&waitLayout()&&playback_.mode()==imeMode,"IME commit through zoom view inserts Korean once");
        QKeyEvent spacePress(QEvent::KeyPress,Qt::Key_Space,Qt::NoModifier,QStringLiteral(" "));
        QCoreApplication::sendEvent(editorView_,&spacePress);
        check(editor_->toPlainText()==QStringLiteral("앞한글 뒤")&&playback_.mode()==imeMode&&waitLayout(),"zoomed editor Space inserts text instead of toggling playback");
        QKeyEvent backspacePress(QEvent::KeyPress,Qt::Key_Backspace,Qt::NoModifier);
        QCoreApplication::sendEvent(editorView_,&backspacePress);
        check(editor_->toPlainText()==QStringLiteral("앞한글뒤")&&playback_.mode()==imeMode&&waitLayout(),"zoomed editor Backspace edits text not prompter reset");
        zoomControl->setCurrentIndex(zoomControl->findData(100));editorView_->clearFocus();setFocus();

        // Actual alignment toolbar: selection contract, mixed feedback and undo.
        {
            const QString sample=QStringLiteral("첫 문단\n\n둘 문단\n");
            editor_->setPlainText(sample);select(0,0);
            auto *left=button("alignLeft");auto *middle=button("alignCenter");auto *right=button("alignRight");
            auto *notice=findChild<QLabel*>("alignmentStatus");
            auto allChecked=[&](QPushButton *expected){return left->isChecked()==(expected==left)&&middle->isChecked()==(expected==middle)&&right->isChecked()==(expected==right);};
            auto alignAt=[&](int n){return editor_->document()->findBlockByNumber(n).blockFormat().alignment();};
            auto selectAll=[&]{select(0,editor_->document()->characterCount()-1);};
            left->click();
            check(allChecked(left)&&notice->text()==QStringLiteral("전체 대본 · 왼쪽")&&alignAt(3)==Qt::AlignLeft&&globalAlignment(*editor_->document())==Qt::AlignLeft,"alignment no selection applies entire document including trailing empty paragraph");
            const int third=editor_->document()->findBlockByNumber(2).position();
            select(1,third);middle->click();
            check(alignAt(0)==Qt::AlignHCenter&&alignAt(1)==Qt::AlignHCenter&&alignAt(2)==Qt::AlignLeft&&alignAt(3)==Qt::AlignLeft&&globalAlignment(*editor_->document())==Qt::AlignLeft&&allChecked(middle),"alignment partial and empty paragraphs included, next block boundary excluded");
            select(third,1);check(allChecked(middle)&&notice->text()==QStringLiteral("선택 문단 · 가운데"),"alignment reverse selection same active state");
            const int thirdInterior=third+1;
            select(1,thirdInterior);check(allChecked(nullptr)&&notice->text()==QStringLiteral("선택 문단 · 혼합 정렬"),"mixed selected paragraph alignment clears all active buttons");
            select(1,1);check(allChecked(nullptr)&&notice->text()==QStringLiteral("전체 대본 · 혼합 정렬"),"no selection shows actual whole-document mixed alignment");
            select(thirdInterior,1);right->click();
            check(alignAt(0)==Qt::AlignRight&&alignAt(1)==Qt::AlignRight&&alignAt(2)==Qt::AlignRight&&alignAt(3)==Qt::AlignLeft&&globalAlignment(*editor_->document())==Qt::AlignLeft&&allChecked(right),"reverse partial selection aligns exactly affected paragraphs");
            button("undoEdit")->click();select(1,thirdInterior);
            check(alignAt(0)==Qt::AlignHCenter&&alignAt(1)==Qt::AlignHCenter&&alignAt(2)==Qt::AlignLeft&&allChecked(nullptr),"alignment toolbar undo restores mixed state");
            button("redoEdit")->click();select(1,thirdInterior);
            check(alignAt(0)==Qt::AlignRight&&alignAt(2)==Qt::AlignRight&&allChecked(right),"alignment toolbar redo restores uniform selection");
            selectAll();middle->click();
            check(alignAt(0)==Qt::AlignHCenter&&alignAt(1)==Qt::AlignHCenter&&alignAt(2)==Qt::AlignHCenter&&alignAt(3)==Qt::AlignHCenter&&globalAlignment(*editor_->document())==Qt::AlignHCenter&&allChecked(middle)&&notice->text()==QStringLiteral("전체 대본 · 가운데"),"exact whole selection updates all paragraphs and default");
            select(0,0);middle->click();check(allChecked(middle)&&editor_->toPlainText()==sample,"click active alignment remains active and never changes text");
            log<<"UI_ALIGNMENT_PASS whole=1 partial=1 empty=1 boundary=1 reverse=1 mixed=1 undo_redo=1\\n";log.flush();
        }
        // Real editor import/export controller, before any file lifecycle UI.
        // Preserve the existing 225 checks and finish with a fresh live worker.
        editor_->setPlainText(QStringLiteral("전체 기본\n부분 서식\n\n끝"));
        select(0,0);applyRowFactor(*editor_->document(),editor_->textCursor(),2.1);
        applyAlignment(*editor_->document(),editor_->textCursor(),Qt::AlignRight);
        QTextCharFormat globalInk;globalInk.setForeground(QColor("#20D040"));applyCharacter(*editor_->document(),editor_->textCursor(),globalInk);
        check(globalRowFactor(*editor_->document())==2.1&&globalAlignment(*editor_->document())==Qt::AlignRight&&globalBrushFormat(*editor_->document()).foreground().color()==QColor("#20D040"),"whole style establishes independent global baseline");
        editor_->undo();check(globalBrushFormat(*editor_->document()).foreground().color()!=QColor("#20D040"),"whole brush baseline undo");
        editor_->redo();check(globalBrushFormat(*editor_->document()).foreground().color()==QColor("#20D040"),"whole brush baseline redo");
        select(0,0);applyRowFactor(*editor_->document(),editor_->textCursor(),2.7);
        editor_->undo();check(globalRowFactor(*editor_->document())==2.1,"global row undo");
        editor_->redo();check(globalRowFactor(*editor_->document())==2.7,"global row redo");
        select(0,0);applyAlignment(*editor_->document(),editor_->textCursor(),Qt::AlignLeft);
        editor_->undo();check(globalAlignment(*editor_->document())==Qt::AlignRight,"global alignment undo");
        editor_->redo();check(globalAlignment(*editor_->document())==Qt::AlignLeft,"global alignment redo");
        select(0,2);QTextCharFormat localInk;localInk.setForeground(QColor("#FF3333"));applyCharacter(*editor_->document(),editor_->textCursor(),localInk);
        applyRowFactor(*editor_->document(),editor_->textCursor(),1.2);applyAlignment(*editor_->document(),editor_->textCursor(),Qt::AlignHCenter);
        check(globalRowFactor(*editor_->document())==2.7&&globalAlignment(*editor_->document())==Qt::AlignLeft&&globalBrushFormat(*editor_->document()).foreground().color()==QColor("#20D040"),"partial edits never replace global baseline");
        // The previous integration section closes the output window.
        // Reopen it through its real UI action before requiring both renderers.
        playback_.reset();pendingFollow_=-1;
        check(waitLayout(),"controller source layout settled");
        if(!output_||!output_->isVisible())button("output")->click();
        check(until([&]{return output_&&output_->isVisible()&&output_->isExposed()&&outSurface_;}),"controller output reopened and exposed");
        log<<"CONTROLLER_RENDER revision="<<revision_<<" snapshot="<<(snapshot_?snapshot_->generation:0)
           <<" preview="<<preview_->renderedGeneration()<<" output="<<outSurface_->renderedGeneration()
           <<" position="<<playback_.position()<<" preview_rows="<<preview_->renderedRows()<<" output_rows="<<outSurface_->renderedRows()<<"\n";log.flush();
        check(waitLayout()&&renderReady(),"controller source document rendered");
        const auto oldDoc=editor_->document();const auto oldRevision=revision_;const auto oldUndo=oldDoc->availableUndoSteps();const auto oldDirty=oldDoc->isModified();
        const auto capture=captureCurrentScript();log<<"CONTROLLER_CAPTURE "<<capture.diagnostic<<"\n";
        check(capture.ok()&&capture.script.text==QStringLiteral("전체 기본\n부분 서식\n\n끝")&&oldDoc->availableUndoSteps()==oldUndo&&oldDoc->isModified()==oldDirty&&revision_==oldRevision,"real editor capture read only");
        auto nativeBytes=txt::encode(capture.script,true);auto decoded=txt::decode(nativeBytes.bytes);
        check(nativeBytes.ok()&&decoded.kind==txt::Kind::Native,"real editor native TXT serialization");
        auto invalid=decoded.script;invalid.characterRuns.append({999999,1,QJsonObject{{"weight",700}}});
        QString why;check(!installScript(invalid,why)&&!why.isEmpty()&&editor_->document()==oldDoc&&revision_==oldRevision&&oldDoc->availableUndoSteps()==oldUndo&&oldDoc->isModified()==oldDirty,"invalid install leaves live editor and engine intact");
        zoomControl->setCurrentIndex(zoomControl->findData(150));
        playback_.setSpeed(10);playback_.toggle();
        check(installScript(decoded.script,why),"validated document installed in actual editor");
        check(editor_->document()!=oldDoc&&editor_->toPlainText()==capture.script.text&&editor_->textCursor().position()==0&&!editor_->document()->isModified()&&!editor_->document()->isUndoAvailable()&&playback_.mode()==Playback::Mode::Paused&&playback_.position()==0&&zoomControl->currentData().toInt()==150,"swap resets cursor history playback but preserves view zoom");
        check(waitLayout()&&renderReady()&&snapshot_->generation==revision_&&snapshot_->input.blocks.size()==editor_->document()->blockCount(),"new document publishes to both surfaces");
        check(fmtAt(0).foreground().color()==QColor("#FF3333")&&fmtAt(3).foreground().color()==QColor("#20D040")&&rowFactor(editor_->document()->begin())==1.2&&globalRowFactor(*editor_->document())==2.7,"restored selection and independent defaults");
        const auto plainInput=txt::decode(QStringLiteral("새 대본\n\n끝").toUtf8());
        check(installScript(plainInput.script,why)&&editor_->toPlainText()==QStringLiteral("새 대본\n\n끝")&&fmtAt(0).foreground().color()==QColor("#20D040")&&rowFactor(editor_->document()->begin())==2.7&&editor_->document()->begin().blockFormat().alignment()==Qt::AlignLeft,"plain import retains global settings only");
        check(waitLayout()&&renderReady(),"plain replacement published");
        const auto newRevision=revision_;select(0,0);editor_->insertPlainText(QStringLiteral("수정 "));
        check(revision_>newRevision&&editor_->document()->isModified()&&button("undoEdit")->isEnabled()&&waitLayout(),"new document change signals and undo button connected");
        button("undoEdit")->click();check(editor_->toPlainText()==QStringLiteral("새 대본\n\n끝")&&button("redoEdit")->isEnabled()&&waitLayout(),"new document undo remains functional");
        button("redoEdit")->click();check(editor_->toPlainText()==QStringLiteral("수정 새 대본\n\n끝")&&waitLayout(),"new document redo remains functional");
        openFind();findQuery_->setText(QStringLiteral("새 대본"));refreshFindResult();
        check(currentMatches().size()==1,"search reads replacement document");
        findPanel_->hide();findRefresh_.stop();zoomControl->setCurrentIndex(zoomControl->findData(100));


        // D3: compare real displayed pixels on the same OS and windows.
        // Fresh worker generation, no old cached rows or scene identity.
        txt::Script picture;picture.settings=txt::defaultSettings();
        picture.text=QStringLiteral("한글 ABC 123 😀\n\n두 번째 문단 English\n마지막 문장");
        auto pictureStyle=picture.settings->value("defaultStyle").toObject();
        pictureStyle.insert("foreground","#FF20D040");pictureStyle.insert("fontSize",45);
        picture.settings->insert("defaultStyle",pictureStyle);picture.settings->insert("background","#FF123456");
        picture.characterRuns={{0,2,QJsonObject{{"foreground","#FFFF3333"},{"weight",700},{"fontSize",60},{"sizeUnit","px"}}},
            {3,3,QJsonObject{{"highlight","#FF204080"},{"underline",true},{"strike",true},{"spacing",2},{"spacingType","absolute"}}}};
        picture.paragraphs={{0,QJsonObject{{"rowFactor",1.7},{"alignment","right"}}},{1,QJsonObject{{"rowFactor",2.5}}}};
        check(installScript(picture,why)&&waitLayout()&&renderReady(),"render roundtrip mixed fixture installed");
        const int alignmentSample=editor_->document()->findBlockByNumber(2).position();
        select(alignmentSample,alignmentSample+1);button("alignCenter")->click();
        check(waitLayout()&&renderReady()&&snapshot_->input.blocks[2].alignment==Qt::AlignHCenter&&snapshot_->input.blocks[0].alignment==Qt::AlignRight,"actual alignment button publishes selected paragraph to both surfaces");
        const auto sourceGeneration=revision_;
        auto beforePicture=captureCurrentScript();auto savedPicture=txt::encode(beforePicture.script,true);
        check(beforePicture.ok()&&savedPicture.ok(),"render roundtrip actual editor captured");
        const auto oldSnapshot=snapshot_;
        const auto oldDocument=editor_->document();const int oldSteps=oldDocument->availableUndoSteps();const bool oldModified=oldDocument->isModified();
        select(0,2);
        const auto plainExport=txt::exportPlainDocument(*oldDocument);
        check(plainExport.ok()&&plainExport.bytes==picture.text.toUtf8()&&editor_->document()==oldDocument&&oldDocument->availableUndoSteps()==oldSteps&&oldDocument->isModified()==oldModified&&revision_==sourceGeneration&&editor_->textCursor().selectionStart()==0&&editor_->textCursor().selectionEnd()==2,"pure TXT export preserves actual editor selection history and engine");
        // Use fixed viewport positions, and require real matching ink on both
        // windows before taking reference images. No screenshot tolerance.
        select(0,0);playback_.pause();
        // Require both reference and restored capture to use the same
        // fully prepared output raster density. A transient base-density
        // frame must not become the reference on Retina hardware.
        const auto captureReady=[&](double pos){
            if(!settled()||!displaySnapshot_||displaySnapshot_!=snapshot_||std::abs(displayPosition_-pos)>1e-7||
                !previewWindow_->isExposed()||!output_||!output_->isExposed()||!outSurface_||
                preview_->renderedGeneration()!=snapshot_->generation||outSurface_->renderedGeneration()!=snapshot_->generation||
                preview_->renderedRows()<=0||outSurface_->renderedRows()<=0)return false;
            const int requested=outputRasterScale(std::min(outSurface_->width()/snapshot_->width,
                outSurface_->height()/snapshot_->height),output_->devicePixelRatio());
            if(requested>1){
                const auto wanted=snapshot_->viewportRange(pos,300);
                if(!sharpCache_||sharpCache_->source!=snapshot_||sharpCache_->scale!=requested||
                    sharpCache_->hide!=outSurface_->hidesMarkers()||sharpCacheSession_!=outputSession_||
                    wanted.first<sharpCache_->first||wanted.second>sharpCache_->last||
                    outSurface_->sharpScale()!=requested||outSurface_->sharpRows()<=0)return false;
            }else if(outSurface_->sharpScale()!=1)return false;
            return true;
        };
        const auto pixelDetails=[&](const char *phase,double pos,const QImage &p,const QImage &o){
            log<<"TXT_CAPTURE "<<phase<<" pos="<<pos
               <<" preview="<<p.width()<<"x"<<p.height()<<" dpr="<<previewWindow_->devicePixelRatio()
               <<" output="<<o.width()<<"x"<<o.height()<<" dpr="<<output_->devicePixelRatio()
               <<" preview_item="<<preview_->width()<<"x"<<preview_->height()
               <<" output_item="<<outSurface_->width()<<"x"<<outSurface_->height()
               <<" sharp="<<outSurface_->sharpScale()<<" sharp_rows="<<outSurface_->sharpRows()
               <<" serial="<<preview_->renderSerial()<<"/"<<outSurface_->renderSerial()
               <<" enter="<<enter_<<" marks="<<preview_->renderedMarks()
               <<" lead="<<lead_<<" background="<<background_.name(QColor::HexArgb)
               <<" preview_canvas="<<preview_->canvasRect().x()<<","<<preview_->canvasRect().y()<<","<<preview_->canvasRect().width()<<","<<preview_->canvasRect().height()
               <<" epoch="<<preview_->renderedDocumentEpoch()<<"/"<<outSurface_->renderedDocumentEpoch()<<"\n";log.flush();
        };
        const auto capturePair=[&](double pos,QImage &p,QImage &o){
            playback_.seek(pos);refreshDisplay();refreshReadingTimes();refreshSharpOutput();
            QImage prevP,prevO;int stable=0;
            const bool ok=until([&]{
                if(!captureReady(pos)||!probe(previewWindow_,preview_,pos).ok()||!probe(output_.get(),outSurface_,pos).ok()){
                    stable=0;prevP={};prevO={};return false;
                }
                p=previewWindow_->grabWindow();o=output_->grabWindow();
                if(p.isNull()||o.isNull()){stable=0;return false;}
                stable=(p==prevP&&o==prevO)?stable+1:1;prevP=p;prevO=o;
                return stable>=3;
            },15000);
            pixelDetails(ok?"reference":"reference_timeout",pos,p,o);return ok;
        };
        const double samplePos=oldSnapshot->positionFor(oldSnapshot->input.blocks[2].offset);
        QImage p0,o0,p1,o1;
        check(capturePair(0,p0,o0)&&capturePair(samplePos,p1,o1),"reference preview and output images at two positions");
        const auto oldPreviewEpoch=preview_->renderedDocumentEpoch(),oldOutputEpoch=outSurface_->renderedDocumentEpoch();
        auto pictureDecoded=txt::decode(savedPicture.bytes);
        check(pictureDecoded.kind==txt::Kind::Native&&installScript(pictureDecoded.script,why)&&waitLayout()&&renderReady()&&revision_>sourceGeneration&&snapshot_!=oldSnapshot,"fresh restored generation rendered");
        check(preview_->renderedDocumentEpoch()>oldPreviewEpoch&&outSurface_->renderedDocumentEpoch()>oldOutputEpoch,
            "explicit document replacement invalidates both scene identities even if updates coalesce");
        auto afterPicture=captureCurrentScript();
        check(afterPicture.ok()&&txt::encode(afterPicture.script,true).bytes==savedPicture.bytes,"actual editor canonical TXT bytes identical after restoration");
        check(editor_->document()->findBlockByNumber(2).blockFormat().alignment()==Qt::AlignHCenter&&editor_->document()->begin().blockFormat().alignment()==Qt::AlignRight,"selected toolbar alignment survives native TXT reopen");
        check(snapshot_->rows.size()==oldSnapshot->rows.size()&&std::abs(snapshot_->end-oldSnapshot->end)<1e-7,"actual restored total geometry identical");
        bool rowsEqual=true;
        for(qsizetype i=0;i<snapshot_->rows.size();++i){
            const auto &a=oldSnapshot->rows[i],&b=snapshot_->rows[i];
            if(a.offset!=b.offset||a.length!=b.length||std::abs(a.y-b.y)>1e-7||std::abs(a.height-b.height)>1e-7||a.image(oldSnapshot->width)!=b.image(snapshot_->width)){rowsEqual=false;break;}
        }
        check(rowsEqual,"actual restored all row offsets heights and rasters identical");
        bool marksEqual=snapshot_->enterImage==oldSnapshot->enterImage;
        for(qsizetype i=0;i<snapshot_->rows.size()&&marksEqual;++i){
            const auto &a=oldSnapshot->rows[i],&b=snapshot_->rows[i];
            marksEqual=a.enter==b.enter&&a.enterX==b.enterX;
        }
        check(marksEqual,"restored Enter marker raster and coordinates exactly identical");
        bool texturesEqual=true;
        for(qsizetype i=0;i<snapshot_->rows.size();++i){
            QPoint aOrigin,bOrigin;
            const auto a=oldSnapshot->rows[i].textureImage(oldSnapshot->width,aOrigin);
            const auto b=snapshot_->rows[i].textureImage(snapshot_->width,bOrigin);
            if(a!=b||aOrigin!=bOrigin){
                texturesEqual=false;log<<"TXT_TEXTURE_DIFF row="<<i<<" old_origin="<<aOrigin.x()<<","<<aOrigin.y()
                    <<" new_origin="<<bOrigin.x()<<","<<bOrigin.y()<<" old_size="<<a.width()<<"x"<<a.height()
                    <<" new_size="<<b.width()<<"x"<<b.height()<<"\n";
            }
        }
        log<<"TXT_TEXTURE_COMPARE exact="<<texturesEqual<<"\n";log.flush();
        check(texturesEqual,"restored cropped texture pixels and origins exactly identical");
        const auto verifyPair=[&](double pos,const QImage &p,const QImage &o){
            QImage actualP,actualO;
            const bool captured=capturePair(pos,actualP,actualO);
            pixelDetails("restored",pos,actualP,actualO);
            log<<"TXT_CAPTURE_COMPARE preview_exact="<<(actualP==p)
               <<" output_exact="<<(actualO==o)
               <<" preview_size_equal="<<(actualP.size()==p.size())
               <<" output_size_equal="<<(actualO.size()==o.size())<<"\n";log.flush();
            const auto diff=[&](const char *which,const QImage &expected,const QImage &actual){
                if(expected==actual||expected.isNull()||actual.isNull()||expected.size()!=actual.size())return;
                const auto a=expected.convertToFormat(QImage::Format_ARGB32),b=actual.convertToFormat(QImage::Format_ARGB32);
                int count=0,minX=a.width(),minY=a.height(),maxX=-1,maxY=-1,maxDelta=0;
                for(int y=0;y<a.height();++y){
                    const auto *pa=reinterpret_cast<const QRgb*>(a.constScanLine(y));
                    const auto *pb=reinterpret_cast<const QRgb*>(b.constScanLine(y));
                    for(int x=0;x<a.width();++x)if(pa[x]!=pb[x]){
                        ++count;minX=std::min(minX,x);minY=std::min(minY,y);maxX=std::max(maxX,x);maxY=std::max(maxY,y);
                        maxDelta=std::max({maxDelta,std::abs(qRed(pa[x])-qRed(pb[x])),std::abs(qGreen(pa[x])-qGreen(pb[x])),
                            std::abs(qBlue(pa[x])-qBlue(pb[x])),std::abs(qAlpha(pa[x])-qAlpha(pb[x]))});
                    }
                }
                log<<"TXT_CAPTURE_DIFF "<<which<<" pixels="<<count<<" bounds="<<minX<<","<<minY<<".."<<maxX<<","<<maxY
                   <<" max_channel_delta="<<maxDelta<<" formats="<<int(expected.format())<<"/"<<int(actual.format())<<"\n";log.flush();
            };
            diff("preview",p,actualP);diff("output",o,actualO);
            return captured&&actualP==p&&actualO==o;
        };
        // Collect both positions before failing so a first-position
        // mismatch cannot suppress the second diagnostic.
        const bool startExact=verifyPair(0,p0,o0);
        const bool laterExact=verifyPair(samplePos,p1,o1);
        check(startExact,"actual preview and output exact pixels at start");
        check(laterExact,"actual preview and output exact pixels at later paragraph");
        // Repeat the start capture after moving to another paragraph. The
        // device-aligned lead must not depend on previous frame composition.
        check(verifyPair(0,p0,o0),"return to start preserves exact lead and glyph pixels");
        log<<"LEAD_PIXEL_STABILITY_PASS exact=1 positions=2 return=1\n";log.flush();
        log<<"TXT_RENDER_MATCH rows="<<snapshot_->rows.size()<<" samples=2 surfaces=2 exact=1\n";log.flush();


        // B: exercise the actual live lifecycle with private temporary files.
        // Dialog decisions are injected only at the guard boundary; writes,
        // decoding, install, state, native undo and real file bytes are real.
        QTemporaryDir fileSandbox;
        check(fileSandbox.isValid(),"file lifecycle isolated temporary directory");
        check(findChild<QAction*>("fileNew")&&findChild<QAction*>("fileOpen")&&findChild<QAction*>("fileSave")&&findChild<QAction*>("fileSaveAs")&&findChild<QAction*>("fileExport")&&button("fileSaveButton")->isEnabled(),"file menu and primary actions enabled");
        auto allow=[] {return true;};auto deny=[] {return false;};
        txt::Script fileDraft;fileDraft.text=QStringLiteral("저장 대본 ABC\n\n끝");
        check(replaceDraft(fileDraft,true,allow,why)&&!activeFile_&&dirtyCurrent(),"new unsaved draft state");
        auto firstPath=fileSandbox.filePath(QStringLiteral("한글 원본.txt"));auto firstStamp=txt::readFile(firstPath).stamp;
        const auto *firstDoc=editor_->document();const auto firstRevision=revision_;
        check(persistObserved(firstStamp,false,why)&&activeFile_&&!sourceProtected_&&!dirtyCurrent()&&editor_->document()==firstDoc&&revision_==firstRevision,"Save As binds committed file without replacing editor");
        const auto firstBytes=txt::readFile(firstPath).bytes;
        check(txt::decode(firstBytes).kind==txt::Kind::Native&&txt::decode(firstBytes).script.text==fileDraft.text,"saved native file exact text");
        select(0,0);editor_->insertPlainText(QStringLiteral("수정 "));
        check(dirtyCurrent()&&editor_->document()->isUndoAvailable(),"edit marks active file dirty");
        editor_->undo();check(!dirtyCurrent(),"undo to saved point clears dirty");
        editor_->redo();check(dirtyCurrent(),"redo away from saved point marks dirty");
        const auto dirtyBytes=scriptDigest();const auto dirtyUndo=editor_->document()->availableUndoSteps();const auto dirtyRedo=editor_->document()->availableRedoSteps();
        const auto dirtyPath=activeFile_->path;
        check(!replaceDraft(txt::Script{},false,deny,why)&&why.isEmpty()&&dirtyCurrent()&&scriptDigest()==dirtyBytes&&activeFile_->path==dirtyPath,"cancel new preserves active dirty document");
        auto exportPath=fileSandbox.filePath("plain.txt");
        check(persistObserved(txt::readFile(exportPath).stamp,true,why)&&txt::readFile(exportPath).bytes==editor_->toPlainText().toUtf8()&&dirtyCurrent()&&activeFile_->path==dirtyPath&&scriptDigest()==dirtyBytes&&editor_->document()->availableUndoSteps()==dirtyUndo&&editor_->document()->availableRedoSteps()==dirtyRedo,"pure export preserves path dirty and history");
        check(!persistObserved(*activeFile_,true,why)&&txt::readFile(firstPath).bytes==firstBytes,"pure export cannot overwrite active source");
        auto outside=txt::readFile(firstPath);
        check(txt::writeFileAtomic(outside.stamp,QByteArray("external change")).ok(),"external modification fixture");
        check(!persistObserved(*activeFile_,false,why)&&dirtyCurrent()&&activeFile_->path==dirtyPath&&txt::readFile(firstPath).bytes=="external change","save conflict preserves external bytes and current edits");
        check(!persistObserved(txt::readFile(firstPath).stamp,false,why)&&txt::readFile(firstPath).bytes=="external change","Save As same path cannot bypass conflict");
        check(!persistObserved(txt::readFile(fileSandbox.filePath("missing/child.txt")).stamp,false,why)&&dirtyCurrent()&&activeFile_->path==dirtyPath,"failed write preserves path and dirty state");
        auto secondPath=fileSandbox.filePath("saved-copy.txt");
        check(persistObserved(txt::readFile(secondPath).stamp,false,why)&&!dirtyCurrent()&&activeFile_->path==txt::readFile(secondPath).stamp.path&&editor_->document()->availableUndoSteps()==dirtyUndo,"Save As to another file clears dirty and preserves undo");
        // Custom canvas setting participates in dirty tracking too.
        const auto beforeCanvas=background_;setPromptBackground(QColor("#ABCDEF"));
        check(dirtyCurrent(),"canvas background change marks file dirty");
        editor_->undo();check(background_==beforeCanvas&&!dirtyCurrent(),"background undo to saved point clears dirty");
        auto plainRead=txt::readFile(exportPath);auto plainDecoded=txt::decode(plainRead.bytes);
        select(0,0);editor_->insertPlainText("X");
        const auto preOpen=scriptDigest();
        check(!loadObserved(plainRead,plainDecoded,true,deny,why)&&why.isEmpty()&&dirtyCurrent()&&scriptDigest()==preOpen,"cancel open preserves unsaved edits");
        auto invalidDecoded=txt::decode(QByteArray("\xff",1));int prompted=0;
        check(!loadObserved(plainRead,invalidDecoded,true,[&]{++prompted;return true;},why)&&prompted==0&&scriptDigest()==preOpen,"invalid file rejected before dirty confirmation");
        auto staleRead=plainRead;check(txt::writeFileAtomic(plainRead.stamp,QByteArray("changed")).ok(),"open race fixture");
        check(!loadObserved(staleRead,plainDecoded,true,allow,why)&&scriptDigest()==preOpen&&dirtyCurrent(),"open rejects changed source after guard");
        plainRead=txt::readFile(exportPath);plainDecoded=txt::decode(plainRead.bytes);
        check(loadObserved(plainRead,plainDecoded,true,allow,why)&&sourceProtected_&&!dirtyCurrent()&&editor_->toPlainText()=="changed","plain open installs protected source cleanly");
        select(0,0);editor_->insertPlainText("draft ");
        check(!persistObserved(*activeFile_,false,why)&&txt::readFile(exportPath).bytes=="changed"&&dirtyCurrent(),"imported original cannot be overwritten");
        const auto importedPath=fileSandbox.filePath("import-v2.txt");
        check(persistObserved(txt::readFile(importedPath).stamp,false,why)&&!sourceProtected_&&!dirtyCurrent()&&txt::readFile(exportPath).bytes=="changed","import migration writes distinct native file");
        auto nativeRead=txt::readFile(secondPath);auto nativeDecoded=txt::decode(nativeRead.bytes);
        check(loadObserved(nativeRead,nativeDecoded,false,allow,why)&&!sourceProtected_&&!dirtyCurrent()&&activeFile_->path==nativeRead.stamp.path,"native reopen binds original stamp");
        select(0,0);editor_->insertPlainText("A");
        check(saveFile()&&!dirtyCurrent()&&txt::decode(txt::readFile(secondPath).bytes).script.text.startsWith("A"),"actual Save command commits to native source");
        check(replaceDraft(txt::Script{},false,allow,why)&&!activeFile_&&!sourceProtected_&&!dirtyCurrent()&&editor_->toPlainText().isEmpty(),"new file resets active path and clean baseline");
        log<<"FILE_LIFECYCLE_PASS isolated=1\n";log.flush();

        // C2: normal startup uses a private app-data slot; tests inject an
        // isolated directory and explicit dialog decisions instead.
        {
            QTemporaryDir recoverySandbox;check(recoverySandbox.isValid(),"recovery controller isolated root");
            const auto recoveryDir=recoverySandbox.filePath("recovery");
            const auto sourcePath=recoverySandbox.filePath("original.txt");
            check(txt::writeFileAtomic(txt::readFile(sourcePath).stamp,QByteArray("original bytes")).ok(),"recovery source sentinel");
            txt::Script recoveryFixture;recoveryFixture.settings=txt::defaultSettings();
            recoveryFixture.text=QStringLiteral("복구 대본 ABC\n\n마지막");
            recoveryFixture.characterRuns={{0,2,QJsonObject{{"foreground","#FFFF3333"}}}};
            recoveryFixture.settings->insert("background","#FF123456");
            auto fixtureBytes=txt::encode(recoveryFixture,true);
            check(fixtureBytes.ok(),"recovery controller rich fixture");
            {
                txt::RecoveryStore seed(recoveryDir);
                check(seed.acquire(why)&&seed.checkpoint({fixtureBytes.bytes,txt::readFile(sourcePath).stamp.path},why),"seed prior session recovery");
            }
            const auto recoverySlot=QDir(recoveryDir).filePath("draft.recovery");
            const auto beforeCancel=txt::readFile(recoverySlot);
            const auto cancelDigest=scriptDigest();
            check(!attachRecovery(recoveryDir,[](const txt::RecoveryRead &){return RecoveryChoice::Cancel;},why,40)&&why.isEmpty()&&!recovery_&&!recoveryTimer_.isActive()&&scriptDigest()==cancelDigest&&txt::sameStamp(beforeCancel.stamp,txt::readFile(recoverySlot).stamp),"startup cancel preserves checkpoint and live editor");
            {
                txt::RecoveryStore other(recoveryDir);check(other.acquire(why),"simulated other instance owns recovery");
                check(!attachRecovery(recoveryDir,[](const txt::RecoveryRead &){return RecoveryChoice::Discard;},why,40)&&!why.isEmpty()&&txt::sameStamp(beforeCancel.stamp,txt::readFile(recoverySlot).stamp),"second instance cannot initialize or discard");
            }
            check(attachRecovery(recoveryDir,[](const txt::RecoveryRead &){return RecoveryChoice::Restore;},why,40)&&recoveryTimer_.isActive()&&recoveredDraft_&&sourceProtected_&&!activeFile_&&dirtyCurrent(),"startup restore attaches real timer and dirty untitled draft");
            check(editor_->toPlainText()==recoveryFixture.text&&fmtAt(0).foreground().color()==QColor("#FF3333")&&background_==QColor("#123456")&&!editor_->document()->isUndoAvailable()&&txt::sameStamp(beforeCancel.stamp,txt::readFile(recoverySlot).stamp),"restore preserves text style background and prior checkpoint");
            check(!persistObserved(txt::readFile(sourcePath).stamp,false,why)&&txt::readFile(sourcePath).bytes=="original bytes"&&dirtyCurrent(),"restored draft cannot overwrite original hint");
            check(!persistObserved(txt::readFile(recoverySlot).stamp,false,why)&&txt::sameStamp(beforeCancel.stamp,txt::readFile(recoverySlot).stamp),"general save cannot overwrite private recovery slot");
            select(0,0);editor_->insertPlainText(QStringLiteral("추가 "));
            const auto revisionAtEdit=revision_;
            const auto afterEditDigest=scriptDigest();
            check(until([&]{if(recoveryJob_.valid())return false;const auto rr=recovery_->read();return rr.state==txt::RecoveryState::Ready&&txt::decode(rr.draft.nativeBytes).script.text==editor_->toPlainText()&&recoveryHandled_==recoveryRevision_;},5000),"real timer writes latest unsaved edit");
            check(dirtyCurrent()&&revision_==revisionAtEdit&&scriptDigest()==afterEditDigest&&editor_->document()->isUndoAvailable()&&!activeFile_,"checkpoint read only for live editor and renderer");
            auto checkpointBeforeCancel=txt::readFile(recoverySlot);
            check(!replaceDraft(txt::Script{},false,deny,why)&&txt::sameStamp(checkpointBeforeCancel.stamp,txt::readFile(recoverySlot).stamp)&&dirtyCurrent(),"cancel replacement retains recovery");
            auto recoveryExport=recoverySandbox.filePath("export.txt");
            check(persistObserved(txt::readFile(recoveryExport).stamp,true,why)&&dirtyCurrent()&&txt::sameStamp(checkpointBeforeCancel.stamp,txt::readFile(recoverySlot).stamp),"pure export never clears recovery");
            check(!persistObserved(txt::readFile(recoverySandbox.filePath("missing/failed.txt")).stamp,false,why)&&dirtyCurrent()&&txt::sameStamp(checkpointBeforeCancel.stamp,txt::readFile(recoverySlot).stamp),"failed save retains recovery");
            auto recoverySave=recoverySandbox.filePath("restored.txt");
            check(persistObserved(txt::readFile(recoverySave).stamp,false,why)&&!dirtyCurrent()&&!recoveredDraft_&&!sourceProtected_&&recovery_->read().state==txt::RecoveryState::Missing&&txt::readFile(sourcePath).bytes=="original bytes","successful native Save As clears recovery only");
            select(0,0);editor_->insertPlainText("X");
            check(until([&]{return !recoveryJob_.valid()&&recovery_->read().state==txt::RecoveryState::Ready;},5000),"second edited draft checkpoint");
            editor_->undo();
            check(until([&]{return !recoveryJob_.valid()&&recovery_->read().state==txt::RecoveryState::Missing;},5000)&&!dirtyCurrent(),"undo to clean saved state clears recovery");
            setPromptBackground(QColor("#ABCDEF"));
            check(until([&]{if(recoveryJob_.valid())return false;const auto rr=recovery_->read();return rr.state==txt::RecoveryState::Ready&&txt::decode(rr.draft.nativeBytes).script.settings->value("background")=="#FFABCDEF";},5000),"background-only change checkpoint");
            check(replaceDraft(txt::Script{},false,allow,why)&&recovery_->read().state==txt::RecoveryState::Missing&&!dirtyCurrent(),"confirmed replacement clears previous recovery");
            recoveryTimer_.stop();recovery_.reset();recoveryRoot_.clear();
            check(!recoveryTimer_.isActive()&&txt::readFile(sourcePath).bytes=="original bytes","test recovery released without touching original");
            // Corrupt slot is never silently overwritten; cancel and explicit
            // discard are the only startup choices until repaired.
            QFile damaged(recoverySlot);check(damaged.open(QIODevice::WriteOnly)&&damaged.write("damaged")==7&&damaged.flush(),"corrupt recovery fixture");damaged.close();
            check(!attachRecovery(recoveryDir,[](const txt::RecoveryRead &rr){return rr.state==txt::RecoveryState::Error?RecoveryChoice::Cancel:RecoveryChoice::Restore;},why,40)&&txt::readFile(recoverySlot).bytes=="damaged","corrupt startup cancel preserves bytes");
            check(attachRecovery(recoveryDir,[](const txt::RecoveryRead &){return RecoveryChoice::Discard;},why,40)&&recovery_->read().state==txt::RecoveryState::Missing,"explicit corrupt recovery discard starts clean");
            recoveryTimer_.stop();recovery_.reset();recoveryRoot_.clear();
            log<<"RECOVERY_CONTROLLER_PASS interval_ms=40 isolated=1\n";log.flush();
        }



        // C3: use the extracted, packaged executable itself. Kill a child
        // after its real timer committed the draft; no graceful destructor.
        {
            QTemporaryDir crashSandbox;check(crashSandbox.isValid(),"crash process isolated directory");
            const auto crashRoot=crashSandbox.path();const QDir root(crashRoot);
            check(txt::writeFileAtomic(txt::readFile(root.filePath("probe.token")).stamp,"studio-prompter-crash-test-v1").ok()&&
                  txt::writeFileAtomic(txt::readFile(root.filePath("original.txt")).stamp,"original bytes").ok(),"crash test sentinel files");
            const auto crashSlot=root.filePath("recovery/draft.recovery");
            const auto crashLock=root.filePath("recovery/writer.lock");
            QProcess writer;
            writer.start(QCoreApplication::applicationFilePath(),QStringList{"--recovery-probe",crashRoot,"write"});
            check(writer.waitForStarted(10000),"packaged writer subprocess started");
            check(until([&]{return txt::readFile(root.filePath("write.result")).bytes=="READY"||writer.state()==QProcess::NotRunning;},20000)&&
                  writer.state()!=QProcess::NotRunning&&txt::readFile(root.filePath("write.result")).bytes=="READY","child timer committed checkpoint before kill");
            const auto committed=txt::readFile(crashSlot);
            check(committed.ok()&&QFileInfo::exists(crashLock),"committed checkpoint and live process lock");
            {
                txt::RecoveryStore contender(root.filePath("recovery"));
                check(!contender.acquire(why),"independent live process lock blocks another writer");
            }
            writer.kill();
            check(writer.waitForFinished(10000)&&writer.state()==QProcess::NotRunning,"actual subprocess forcibly terminated");
            check(QFileInfo::exists(crashLock)&&txt::sameStamp(committed.stamp,txt::readFile(crashSlot).stamp),"kill bypassed destructor and preserved committed bytes");
            QProcess reader;
            reader.start(QCoreApplication::applicationFilePath(),QStringList{"--recovery-probe",crashRoot,"restore"});
            check(reader.waitForStarted(10000),"packaged restore subprocess started");
            check(until([&]{return reader.state()==QProcess::NotRunning;},20000),"restore subprocess completed");
            const auto childResult=txt::readFile(root.filePath("restore.result"));
            log<<"CRASH_RESTORE_CHILD exit="<<reader.exitCode()<<" result="<<childResult.bytes<<"\n";log.flush();
            check(reader.exitStatus()==QProcess::NormalExit&&reader.exitCode()==0&&childResult.bytes=="RESTORE_PASS","killed-process recovery restores actual editor and reclaims stale lock");
            check(txt::sameStamp(committed.stamp,txt::readFile(crashSlot).stamp)&&txt::readFile(root.filePath("original.txt")).bytes=="original bytes","restart leaves original and recovery checkpoint intact");
            log<<"RECOVERY_CRASH_PROCESS_PASS killed=1 actual_app=1 isolated=1 geometry=1\n";log.flush();
        }

        // C3: same long mixed-format document, measured while the real
        // playback and both software scene graphs are active. Diagnostic
        // metrics do not substitute for the separate physical FPS gate.
        {
            QTemporaryDir perfSandbox;check(perfSandbox.isValid(),"recovery performance isolated directory");
            check(attachRecovery(perfSandbox.filePath("recovery"),[](const txt::RecoveryRead &){return RecoveryChoice::Cancel;},why,10000),"recovery performance timer attached");
            recoveryTimer_.stop();
            txt::Script longDraft;longDraft.settings=txt::defaultSettings();longDraft.text=text;
            int lineStart=0,lines=0;
            while(lineStart<longDraft.text.size()){
                const int nl=int(longDraft.text.indexOf(u'\n',lineStart));
                const int lineEnd=nl<0?int(longDraft.text.size()):nl;
                if(lineEnd-lineStart>=4&&lines++%20==0)longDraft.characterRuns.append({lineStart,3,QJsonObject{{"foreground","#FFFF3333"},{"weight",700}}});
                if(nl<0)break;lineStart=nl+1;
            }
            check(longDraft.text.size()>=100000&&!longDraft.characterRuns.isEmpty()&&replaceDraft(longDraft,true,allow,why)&&waitLayout()&&renderReady(),"100k mixed recovery fixture rendered");
            const auto reportRecoveryCost=[&](bool follow){
                playback_.reset();followEditorToggle_->setChecked(follow);playback_.setSpeed(10);playback_.toggle();
                until([]{return false;},300);previewMeter_->reset();outputMeter_->reset();
                timing_=TickTiming{};until([]{return false;},1500);
                const auto baselineGap=timing_.maxGap;
                const auto baseP=previewMeter_->read(),baseO=outputMeter_->read();
                previewMeter_->reset();outputMeter_->reset();
                timing_=TickTiming{};const auto priorWrites=recoveryWrites_;const auto rev=revision_;const auto beforePos=playback_.position();QElapsedTimer window;window.start();
                recoveryTimer_.start(500);
                const bool written=until([&]{return recoveryWrites_>priorWrites;},10000);
                recoveryTimer_.stop();const int remaining=std::max(0,1500-int(window.elapsed()));if(remaining)until([]{return false;},remaining);
                const auto nextP=previewMeter_->read(),nextO=outputMeter_->read();
                log<<"RECOVERY_PERF units="<<longDraft.text.size()<<" style_runs="<<longDraft.characterRuns.size()
                   <<" follow="<<int(follow)<<" gui_capture_ms="<<recoveryCaptureMs_<<" worker_encode_ms="<<recoveryEncodeMs_
                   <<" validate_io_ms="<<recoveryIoMs_<<" total_ms="<<recoveryTotalMs_
                   <<" baseline_gap_ms="<<baselineGap<<" checkpoint_gap_ms="<<timing_.maxGap
                   <<" playing_long_gaps="<<timing_.playingGaps
                   <<" baseline_preview_fps="<<baseP.fps<<" baseline_output_fps="<<baseO.fps
                   <<" preview_fps="<<nextP.fps<<" output_fps="<<nextO.fps
                   <<" preview_p95_ms="<<nextP.p95<<" output_p95_ms="<<nextO.p95
                   <<" preview_max_ms="<<nextP.max<<" output_max_ms="<<nextO.max<<"\n";log.flush();
                check(written&&recoveryTotalMs_>0&&timing_.maxGap>0&&baseP.samples>0&&baseO.samples>0&&nextP.samples>0&&nextO.samples>0,"real recovery cost and frame callbacks measured");
                check(playback_.mode()==Playback::Mode::Forward&&playback_.position()>beforePos&&revision_==rev,"checkpoint preserves live playback and layout generation");
                playback_.pause();
                const auto rr=recovery_->read();
                check(rr.state==txt::RecoveryState::Ready&&txt::decode(rr.draft.nativeBytes).script.text==longDraft.text&&dirtyCurrent(),"large live checkpoint exact text and unsaved state");
            };
            reportRecoveryCost(false);
            setPromptBackground(QColor("#112233"));
            reportRecoveryCost(true);
            select(0,0);editor_->insertPlainText("OLD ");
            check(checkpointRecovery()&&recoveryJob_.valid(),"async recovery worker launched");
            const auto launchedRevision=recoveryRevision_;
            editor_->insertPlainText("NEW ");
            check(recoveryRevision_>launchedRevision,"new edit during in-flight checkpoint");
            check(until([&]{return !recoveryJob_.valid();},10000)&&recoveryHandled_==launchedRevision&&recoveryHandled_!=recoveryRevision_,"older completion cannot acknowledge newer edit");
            check(checkpointRecovery()&&until([&]{return !recoveryJob_.valid();},10000)&&recoveryHandled_==recoveryRevision_&&
                  txt::decode(recovery_->read().draft.nativeBytes).script.text==editor_->toPlainText(),"newer checkpoint eventually persists exact live text");
            editor_->insertPlainText("PENDING ");
            check(checkpointRecovery()&&recoveryJob_.valid(),"pending writer before replacement");
            check(replaceDraft(txt::Script{},false,allow,why)&&!recoveryJob_.valid()&&recovery_->read().state==txt::RecoveryState::Missing,"confirmed replacement drains writer before clearing checkpoint");
            recoveryTimer_.stop();recovery_.reset();recoveryRoot_.clear();
            log<<"RECOVERY_PERFORMANCE_EVIDENCE_PASS samples=2 physical_gate=pending\n";log.flush();
        }

        // PHASE06-01B: enumerate actual Qt screens on the hosted desktop.
        // 06-01C1 also binds the actual native window to the selected target.
        {
            refreshScreenInventory();
            check(!screenInventory_.isEmpty()&&monitorResolution_.ready()&&monitorChoice_.automatic&&monitorButton_&&monitorButton_->toolTip().contains(QStringLiteral("논리")),"actual Qt monitor inventory and automatic target");
            if(output_&&output_->isVisible())output_->close();
            refreshControls();
            const auto selected=screenInventory_.front().token;const auto originalRevision=revision_;const auto originalPosition=playback_.position();const auto originalDigest=scriptDigest();
            check(monitorButton_->isEnabled()&&selectMonitor(selected)&&!monitorChoice_.automatic&&monitorResolution_.token==selected,"explicit live monitor choice");
            check(revision_==originalRevision&&playback_.position()==originalPosition&&scriptDigest()==originalDigest,"monitor preference does not alter document layout or playback");
            check(!selectMonitor(nextScreenToken_+1)&&monitorResolution_.token==selected,"unknown monitor token rejected without fallback");
            QTemporaryDir monitorConfig;check(monitorConfig.isValid(),"isolated monitor preference directory");
            {QSettings settings(monitorConfig.filePath("monitor.ini"),QSettings::IniFormat);check(writeMonitorChoice(settings,monitorChoice_),"persist monitor preference");}
            {QSettings settings(monitorConfig.filePath("monitor.ini"),QSettings::IniFormat);const auto restored=readMonitorChoice(settings);
             check(!restored.automatic&&!restored.token&&output::serialize(restored)==output::serialize(monitorChoice_),"monitor preference persists no transient token");}
            button("output")->click();refreshControls();
            check(output_&&output_->isVisible()&&!monitorButton_->isEnabled()&&!selectMonitor(0)&&monitorResolution_.token==selected,"monitor change refused while test window active");
            output_->close();refreshControls();
            check(monitorButton_->isEnabled()&&selectMonitor(0)&&monitorChoice_.automatic&&monitorResolution_.ready(),"explicit automatic selection restored after close");
            log<<"OUTPUT_SCREEN_INVENTORY_PASS screens="<<screenInventory_.size()<<" routing=active isolated=1\n";log.flush();
        }

        // Native window routing / fullscreen on the real hosted desktop.
        // Actual taskbar/Dock, multi-monitor and mixed-DPI validation later.
        {
            txt::Script fixture;fixture.text=QStringLiteral("송출 화면 검사 ABC\n\n마지막");
            check(replaceDraft(fixture,false,allow,why)&&waitLayout(),"output session test fixture ready");
            refreshScreenInventory();check(!screenInventory_.isEmpty(),"hosted output target exists");
            const auto token=screenInventory_.front().token;check(selectMonitor(token),"select actual hosted output target");
            const auto revision=revision_;const auto digest=scriptDigest();const auto pos=playback_.position();
            button("output")->click();
            check(until([&]{return output_&&output_->isVisible()&&output_->isExposed()&&output_->screen()==screenForToken(token)&&outSurface_->renderedGeneration()==revision&&outSurface_->renderedRows()>0;}),"selected native screen receives current rendered document");
            check(outputTarget_.token==token&&!outputFullscreen_&&fullscreenButton_->isEnabled()&&output_->cursor().shape()==Qt::BlankCursor,"windowed session pinned to selected target and cursor hidden");
            const auto normal=output_->geometry();const auto session=outputSession_;
            fullscreenButton_->click();
            const bool entered=until([&]{return output_->isVisible()&&output_->windowState()==Qt::WindowFullScreen&&output_->screen()==screenForToken(token)&&output_->isExposed()&&outputModeSettled(true);},15000);
            log<<"NATIVE_MODE enter pending="<<nativeModePending_<<" completed="<<nativeModeCompletions_<<" state="<<int(output_->windowState())<<" exposed="<<output_->isExposed()<<" target="<<(output_->screen()==screenForToken(token))<<"\n";log.flush();
            check(entered,"native fullscreen requested and confirmed on selected screen");
            check(outputFullscreen_&&outputSession_==session&&outSurface_->renderedGeneration()==revision,"fullscreen preserves output session and document");
            fullscreenButton_->click();
            const bool exited=until([&]{return output_->isVisible()&&output_->windowState()!=Qt::WindowFullScreen&&output_->screen()==screenForToken(token)&&output_->isExposed()&&outputModeSettled(false);},15000);
            log<<"NATIVE_MODE exit pending="<<nativeModePending_<<" completed="<<nativeModeCompletions_<<" state="<<int(output_->windowState())<<" exposed="<<output_->isExposed()<<" target="<<(output_->screen()==screenForToken(token))<<" size="<<output_->width()<<"x"<<output_->height()<<"\n";log.flush();
            check(exited,"native fullscreen returns to windowed target");
            check(until([&]{return !outputFullscreen_&&outputSession_==session&&output_->size()==constrainedOutputRect(normal,screenForToken(token)).size();}),"windowed size restored without new session");
            check(renderReady()&&requireOutputPixels("native windowed return"),"actual output pixels after fullscreen transition");
            check(revision_==revision&&scriptDigest()==digest&&playback_.position()==pos,"output mode transitions preserve document and paused position");
#ifdef Q_OS_MACOS
            const auto nativeBefore=nativeModeCompletions_;
            fullscreenButton_->click();fullscreenButton_->click();
            check(until([&]{return output_->isVisible()&&output_->isExposed()&&output_->windowState()!=Qt::WindowFullScreen&&output_->screen()==screenForToken(token)&&outputModeSettled(false)&&nativeModeCompletions_==nativeBefore+2;}),"rapid native reversal completes both AppKit transitions");
            check(!outputFullscreen_&&outputSession_==session&&output_->size()==constrainedOutputRect(normal,screenForToken(token)).size()&&revision_==revision&&scriptDigest()==digest&&playback_.position()==pos&&requireOutputPixels("rapid native reversal"),"rapid reversal restores same window document position and pixels");
#endif
            // Simulate loss of the pinned target, not a physical hotplug.
            // Even automatic preferences must not authorize a fallback for
            // an existing session.
            playback_.setSpeed(10);playback_.toggle();outputTarget_.token=nextScreenToken_+1;
            validateOutputTarget();
            check(!output_->isVisible()&&playback_.mode()==Playback::Mode::Paused&&!outputNotice_->text().isEmpty()&&monitorButton_->isEnabled(),"lost pinned output target stops and warns without fallback");
            check(startOutput()&&outputSession_==session+1&&outputTarget_.token==token&&outputNotice_->text().isEmpty(),"explicit restart creates fresh pinned session");
            const auto beforeClose=playback_.position();playback_.setSpeed(10);playback_.toggle();stopOutput();
            check(!output_->isVisible()&&playback_.mode()==Playback::Mode::Forward&&playback_.position()==beforeClose,"normal output stop leaves rehearsal playback unchanged");
            playback_.pause();check(selectMonitor(0),"return to automatic preference");
            log<<"OUTPUT_NATIVE_SESSION_PASS actual_window=1 fullscreen=1 physical_hotplug=pending\n";log.flush();
        }

        // C2: real app event dispatch, not direct calls to shortcut handlers.
        {
            txt::Script fixture;fixture.text=QStringLiteral("단축키 송출 검사 ABC\n\n마지막");
#ifdef Q_OS_MACOS
            // Enough content for real playback during an asynchronous gather.
            for(int i=0;i<32;++i)fixture.text+=QStringLiteral("\n송출 테스트 ABC");
#endif
            check(replaceDraft(fixture,false,allow,why)&&waitLayout(),"output shortcut fixture ready");
            auto sendKey=[&](QObject *target,int keyCode,Qt::KeyboardModifiers mods=Qt::NoModifier,bool repeat=false){
                QKeyEvent e(QEvent::KeyPress,keyCode,mods,QString(),repeat);QCoreApplication::sendEvent(target,&e);
            };
            for(int k:{Qt::Key_F5,Qt::Key_F11,Qt::Key_Escape}){
                auto collision=LineKeys{};collision.keys[0]=QKeySequence(k);check(!collision.valid(),"output key reserved against line shortcut collision");
            }
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"operator non-editing focus for output shortcuts");
            const auto digest=scriptDigest();const auto rev=revision_;const auto pos=playback_.position();
            const auto beforeStart=outputSession_;sendKey(this,Qt::Key_F5,Qt::NoModifier,true);
            check(outputSession_==beforeStart&&!output_->isVisible(),"repeated F5 does not start output");
            sendKey(this,Qt::Key_F5);
            check(until([&]{return output_&&output_->isVisible()&&output_->isExposed()&&outSurface_->renderedGeneration()==rev;}),"F5 starts actual output session");
            const auto session=outputSession_;
            sendKey(output_.get(),Qt::Key_F5,Qt::NoModifier,true);
            check(output_->isVisible()&&outputSession_==session,"repeated F5 does not stop output");
            sendKey(output_.get(),Qt::Key_F11);
            check(until([&]{return output_->isVisible()&&output_->windowState()==Qt::WindowFullScreen&&output_->isExposed()&&outputModeSettled(true);}),"F11 from output enters native fullscreen");
            sendKey(output_.get(),Qt::Key_F11,Qt::NoModifier,true);
            check(outputFullscreen_,"repeated F11 ignored");
            auto dbl=[&](Qt::MouseButton b){
                const QPointF pt(20,20);
                QMouseEvent e(QEvent::MouseButtonDblClick,pt,pt,output_->mapToGlobal(pt.toPoint()),b,b,Qt::NoModifier);
                QCoreApplication::sendEvent(output_.get(),&e);
            };
            dbl(Qt::RightButton);check(outputFullscreen_,"right double-click not a fullscreen command");
            dbl(Qt::LeftButton);
            check(until([&]{return output_->isVisible()&&output_->windowState()!=Qt::WindowFullScreen&&output_->isExposed()&&outputModeSettled(false);}),"left double-click exits fullscreen");
            dbl(Qt::LeftButton);
            check(until([&]{return output_->isVisible()&&output_->windowState()==Qt::WindowFullScreen&&output_->isExposed()&&outputModeSettled(true);}),"left double-click enters fullscreen");
            sendKey(output_.get(),Qt::Key_Escape,Qt::ShiftModifier);
            check(output_->isVisible(),"modified Escape is not output close");
            sendKey(output_.get(),Qt::Key_Escape);
#ifdef Q_OS_MACOS
            check(nativeClosePending_&&output_->opacity()==0.0&&!gatherButton_->isEnabled()&&!startOutput(),"Escape immediately removes visible script and guards restart during native close");
            check(until([&]{return !nativeClosePending_&&!output_->isVisible()&&outputModeSettled(false);}),"Escape waits for actual native fullscreen teardown");
#endif
            check(!output_->isVisible()&&isVisible()&&!gatherButton_->isEnabled(),"Escape closes only output");
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"operator focus restored");
            sendKey(this,Qt::Key_F11);check(!output_->isVisible(),"F11 never starts a stopped output");
            // Text input receives ordinary key events, no output action.
            editorView_->focusEditor();
            sendKey(editor_,Qt::Key_F5);check(!output_->isVisible(),"editor F5 does not start output");
            check(revision_==rev&&scriptDigest()==digest&&playback_.position()==pos,"shortcut mode changes preserve document and position");
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"operator focus before gather test");
            sendKey(this,Qt::Key_F5);
            check(output_->isVisible()&&gatherButton_->isEnabled(),"gather enabled only during output");
            const auto stored=output::serialize(monitorChoice_);
            const auto selectedToken=monitorChoice_.token;
            const auto beforeGather=outputSession_;
            auto *operatorScreen=windowHandle()->screen();check(operatorScreen!=nullptr,"actual operator screen available");
            const auto operatorToken=screenTokens_.value(operatorScreen);
            sendKey(output_.get(),Qt::Key_F11);
            const bool gatherFull=until([&]{return output_->isVisible()&&output_->windowState()==Qt::WindowFullScreen&&output_->isExposed()&&outputModeSettled(true);});
            log<<"NATIVE_MODE before_gather intent="<<outputFullscreen_<<" pending="<<nativeModePending_<<" close_pending="<<nativeClosePending_<<" completed="<<nativeModeCompletions_<<" visible="<<output_->isVisible()<<" exposed="<<output_->isExposed()<<" state="<<int(output_->windowState())<<" target="<<(output_->screen()==screenForToken(outputTarget_.token))<<" notice="<<outputNotice_->text()<<"\n";log.flush();
            check(gatherFull,"fullscreen before gather");
            playback_.setSpeed(10);playback_.toggle();const auto gatherPos=playback_.position();
            const auto gatherStalls=playback_.stalls();
            QElapsedTimer gatherElapsed;gatherElapsed.start();
            gatherButton_->click();
            check(playback_.mode()==Playback::Mode::Forward&&playback_.position()==gatherPos&&output::serialize(monitorChoice_)==stored&&monitorChoice_.token==selectedToken,"gather preserves playback and configured next target");
#ifdef Q_OS_MACOS
            check(nativeClosePending_&&pendingGather_.has_value()&&outputSession_==beforeGather&&output_->opacity()==0.0,"gather removes visible old content before native teardown without overlapping sessions");
            check(until([&]{return !nativeClosePending_&&outputSession_==beforeGather+1&&output_&&output_->isVisible();}),"gather waits for native exit then creates a fresh window");
            const auto gatherMs=gatherElapsed.elapsed();
            const double gatherDelta=playback_.position()-gatherPos;
            const double gatherLimit=90.0*(gatherMs/1000.0+0.05);
            log<<"GATHER_CLOCK mode="<<int(playback_.mode())<<" speed="<<playback_.speed()
               <<" stalls_before="<<gatherStalls<<" stalls_after="<<playback_.stalls()
               <<" position_before="<<gatherPos<<" position_after="<<playback_.position()
               <<" end="<<playback_.end()<<" delta="<<gatherDelta<<" elapsed_ms="<<gatherMs
               <<" max_delta="<<gatherLimit<<" preference_same="<<(output::serialize(monitorChoice_)==stored)
               <<" token_same="<<(monitorChoice_.token==selectedToken)
               <<" pin="<<outputTopmost_<<" notice="<<outputNotice_->text()<<"\n";log.flush();
            check(playback_.mode()==Playback::Mode::Forward&&playback_.speed()==10&&playback_.stalls()==gatherStalls&&gatherDelta>=0&&gatherDelta<=gatherLimit&&output::serialize(monitorChoice_)==stored&&monitorChoice_.token==selectedToken,"asynchronous gather preserves live forward clock and preference");
#else
            Q_UNUSED(gatherStalls);Q_UNUSED(gatherElapsed);
#endif
            check(output_&&output_->isVisible()&&outputSession_==beforeGather+1&&outputGathered_&&outputTarget_.token==operatorToken&&!outputFullscreen_,"gather creates one fresh windowed session on operator screen");
            playback_.pause();
            check(until([&]{return output_->isExposed()&&output_->screen()==operatorScreen&&output_->windowState()!=Qt::WindowFullScreen&&outSurface_->renderedGeneration()==rev;}),"gathered native window rendered on operator screen");
            check(requireOutputPixels("gathered output")&&revision_==rev&&scriptDigest()==digest,"gathered output exact current document");
            // Modal/input guards must not trigger output close. Dispatch to
            // actual editor and a modal dialog, not a synthetic policy stub.
            editorView_->focusEditor();sendKey(editor_,Qt::Key_Escape);sendKey(editor_,Qt::Key_F11);
            check(output_->isVisible()&&!outputFullscreen_,"editor Escape and F11 do not control output");
            {
                QDialog modal(this);modal.setModal(true);modal.show();
                check(until([&]{return QApplication::activeModalWidget()==&modal;}),"modal dialog active");
                sendKey(output_.get(),Qt::Key_F5);sendKey(output_.get(),Qt::Key_F11);sendKey(output_.get(),Qt::Key_Escape);
                check(output_->isVisible()&&!outputFullscreen_,"modal blocks all output shortcuts");modal.close();
            }
            sendKey(output_.get(),Qt::Key_F5);
            check(!output_->isVisible()&&!outputGathered_&&output::serialize(monitorChoice_)==stored,"F5 stops gathered window without changing preference");
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"operator focus before configured restart");
            sendKey(this,Qt::Key_F5);
            check(output_->isVisible()&&!outputGathered_&&outputTarget_.token==monitorResolution_.token,"restart uses configured monitor not temporary gather target");
            sendKey(output_.get(),Qt::Key_Escape);
            check(!output_->isVisible()&&isVisible()&&revision_==rev&&scriptDigest()==digest,"output shortcuts leave operator document intact");
#ifdef Q_OS_MACOS
            check(startOutput()&&until([&]{return output_->isExposed();}),"fresh session exposed before transition cancellation");
            const auto cancelledSession=outputSession_;
            sendKey(output_.get(),Qt::Key_F11);sendKey(output_.get(),Qt::Key_Escape);
            check(nativeClosePending_&&output_->opacity()==0.0,"Escape during native entry immediately blanks output");
            check(until([&]{return !nativeClosePending_&&!output_->isVisible()&&outputModeSettled(false);})&&outputSession_==cancelledSession&&!pendingGather_&&revision_==rev&&scriptDigest()==digest,"cancelled native entry exits without stale restart or document change");
#endif
            log<<"OUTPUT_SHORTCUT_GATHER_PASS actual_window=1 physical_multi_screen=pending\n";log.flush();
        }

        // Opt-in geometry controller, exercised against both actual windows.
        // No file/UI activation until the complete document lifecycle is ready.
        {
            txt::Script fixture;fixture.settings=txt::defaultSettings();
            QString body;for(int i=0;i<32;++i)body+=QStringLiteral("ABC 가나다 1234567890 ABCDEFG HIJKLMN\n");
            fixture.text=body;
            check(replaceDraft(fixture,false,allow,why)&&waitLayout(),"geometry fixture installed through classic document path");
            toggle("lead")->setChecked(true);toggle("enter")->setChecked(false);toggle("mirror")->setChecked(false);toggle("mirrorY")->setChecked(false);
            check(startOutput()&&waitLayout()&&renderReady(),"geometry fixture both native windows ready");
            const auto digest=scriptDigest();const auto initialRevision=revision_;
            output::Geometry g;g.canvasHeight=720;g.marginLeft=1800;g.marginRight=800;g.marginTop=1800;g.marginBottom=2200;
            g.leadPosition=3500;g.leadColor="#FF00FF00";g.leadThicknessHalfPx=40;g.startMode="custom";g.startPosition=7500;g.endMode="top";
            check(applyOutputGeometry(g)&&revision_==initialRevision+1&&waitLayout()&&renderReady(),"configured shared geometry publishes to both surfaces");
            check(snapshot_->input.outputGeometry&&snapshot_->input.outputGeometry->json()==g.json()&&snapshot_->height==720&&snapshot_->margin==173&&snapshot_->marginRight==77&&snapshot_->clipTop()==130&&snapshot_->clipBottom()==562,"configured canvas and independently rounded safe margins");
            check(playback_.position()==0&&playback_.end()==snapshot_->end&&std::abs(snapshot_->startY()-540)<1e-7&&std::abs(snapshot_->leadY()-252)<1e-7,"configured home and end use shared scroll coordinates");
            const auto off=snapshot_->input.blocks[7].offset;
            playback_.seek(snapshot_->positionFor(off)+snapshot_->rowHeightFor(off)*.25);refreshDisplay();
            check(until([&]{return probe(previewWindow_,preview_,displayPosition_).ok()&&probe(output_.get(),outSurface_,displayPosition_).ok();}),"configured actual glyph pixels on preview and output");
            check(snapshot_->anchorAt(playback_.position())==off,"configured reading anchor identifies current paragraph row");
            const auto sample=[&](QQuickWindow *window,Surface *surface,double x,double y){
                const auto im=window->grabWindow().convertToFormat(QImage::Format_RGB32);if(im.isNull())return QColor();
                const auto rect=surface->canvasRect();
                const int px=int((rect.left()+rect.width()*x)*im.width()/surface->width());
                const int py=int((rect.top()+rect.height()*y)*im.height()/surface->height());
                if(px<0||px>=im.width()||py<0||py>=im.height())return QColor();
                return im.pixelColor(px,py);
            };
            const auto green=[](const QColor &c){return c.isValid()&&c.green()>170&&c.red()<45&&c.blue()<45;};
            const auto dark=[](const QColor &c){return c.isValid()&&std::max({c.red(),c.green(),c.blue()})<20;};
            check(until([&]{return green(sample(previewWindow_,preview_,.04,.35))&&green(sample(output_.get(),outSurface_,.04,.35));}),"lead actual color and configured vertical position on both surfaces");
            // Count bright pixels in the clipped interior margin regions.
            // Exclude the independent lead strip and antialiased clip edges.
            auto marginsDark=[&](QQuickWindow *window,Surface *surface,bool fx,bool fy){
                const auto im=window->grabWindow().convertToFormat(QImage::Format_RGB32);if(im.isNull())return false;
                const auto rect=surface->canvasRect();
                const double sx=im.width()/surface->width(),sy=im.height()/surface->height();
                const double w=rect.width()*sx,h=rect.height()*sy;
                if(w<30||h<30)return false;
                int tested=0,bright=0;
                for(int y=int(rect.top()*sy)+3;y<int(rect.bottom()*sy)-3;y+=2){
                    for(int x=int(rect.left()*sx)+3;x<int(rect.right()*sx)-3;x+=2){
                        double u=(x-rect.left()*sx)/w,v=(y-rect.top()*sy)/h;if(fx)u=1-u;if(fy)v=1-v;
                        if(std::abs(v-.35)<.025)continue;
                        if(u>.015&&u<.985&&v>.015&&v<.985&&(u<.15||u>.95||v<.15||v>.81)){
                            ++tested;auto c=im.pixel(x,y);if(std::max({qRed(c),qGreen(c),qBlue(c)})>35)++bright;
                        }
                    }
                }
                return tested>100&&bright==0;
            };
            check(marginsDark(previewWindow_,preview_,false,false)&&marginsDark(output_.get(),outSurface_,false,false),"fixed safe-area margins contain no glyph pixels");
            const auto pos=playback_.position();const auto rev=revision_;const auto same=snapshot_;const auto scene=outSurface_->renderSerial();
            g.leadOpacity=50;g.leadColor="#FFFF0000";g.leadThicknessHalfPx=24;
            check(applyOutputGeometry(g)&&revision_==rev&&snapshot_==same&&playback_.position()==pos&&!worker_.busy(),"paint-only lead appearance never rebuilds layout");
            check(until([&]{auto c=sample(output_.get(),outSurface_,.04,.35);return outSurface_->renderSerial()>scene&&c.isValid()&&c.red()>95&&c.red()<165&&c.green()<25&&c.blue()<25;}),"actual lead opacity and color update without layout");
            g.leadVisible=false;check(applyOutputGeometry(g)&&revision_==rev&&until([&]{return dark(sample(previewWindow_,preview_,.04,.35))&&dark(sample(output_.get(),outSurface_,.04,.35));}),"hidden lead remains same reading coordinate and disappears on both");
            g.leadVisible=true;g.leadOpacity=100;g.leadColor="#FF00FF00";g.leadThicknessHalfPx=40;
            check(applyOutputGeometry(g)&&revision_==rev,"restore lead paint without layout");
            toggle("mirror")->setChecked(true);toggle("mirrorY")->setChecked(true);
            check(until([&]{return probe(output_.get(),outSurface_,displayPosition_).ok()&&green(sample(output_.get(),outSurface_,.96,.65))&&green(sample(previewWindow_,preview_,.04,.35));}),"output mirrors geometry and lead independently from normal preview");
            check(marginsDark(output_.get(),outSurface_,true,true),"mirrored safe area clips glyphs");
            toggle("mirror")->setChecked(false);toggle("mirrorY")->setChecked(false);
            const auto beforeChange=playback_.position();const auto beforeSnapshot=snapshot_;
            g.canvasHeight=900;g.leadPosition=4500;g.startPosition=8500;
            check(applyOutputGeometry(g)&&waitLayout()&&renderReady(),"changed aspect and lead publish together");
            check(snapshot_->height==900&&snapshot_->reusedBlocks==snapshot_->input.blocks.size()&&std::abs(playback_.position()-remapPosition(*beforeSnapshot,*snapshot_,beforeChange,{}))<.01,"vertical geometry reuses row rasters and preserves reading anchor");
            check(until([&]{return probe(previewWindow_,preview_,displayPosition_).ok()&&probe(output_.get(),outSurface_,displayPosition_).ok();}),"new aspect actual pixels on both windows");
            const auto invalidRevision=revision_;auto bad=g;bad.marginLeft=4001;
            check(!applyOutputGeometry(bad)&&revision_==invalidRevision&&outputGeometry_->json()==g.json(),"invalid geometry leaves live state unchanged");
            // Superseding requests retain last coherent pair until latest ready.
            auto older=g;older.marginLeft=1200;
            auto latest=g;latest.marginLeft=2400;latest.marginRight=1200;latest.canvasHeight=720;
            check(applyOutputGeometry(older)&&applyOutputGeometry(latest)&&waitLayout()&&renderReady(),"rapid geometry revisions complete latest");
            check(snapshot_->input.outputGeometry->json()==latest.json()&&displaySnapshot_->generation==revision_&&snapshot_->margin==230&&snapshot_->marginRight==115,"superseded geometry never replaces latest");
            check(scriptDigest()==digest,"geometry internal stage leaves classic file digest unchanged");
            // Exercise native history without exposing an unsavable setting to users.
            editor_->document()->clearUndoRedoStacks();editor_->document()->setModified(false);
            const auto historyStart=revision_;const auto historySnapshot=snapshot_;
            const auto historyPosition=playback_.position();
            const auto textBefore=editor_->toPlainText();const auto geometryBefore=*outputGeometry_;
            auto paintEdit=geometryBefore;paintEdit.leadColor="#FFAA33CC";paintEdit.leadOpacity=70;
            check(setOutputGeometry(paintEdit)&&editor_->document()->isUndoAvailable()&&editor_->document()->isModified()&&revision_==historyStart&&snapshot_==historySnapshot,"geometry paint edit records native history without layout");
            const auto paintSteps=editor_->document()->availableUndoSteps();
            check(setOutputGeometry(paintEdit)&&editor_->document()->availableUndoSteps()==paintSteps,"identical geometry is history no-op");
            auto invalid=paintEdit;invalid.marginLeft=4001;
            check(!setOutputGeometry(invalid)&&editor_->document()->availableUndoSteps()==paintSteps&&outputGeometry_->json()==paintEdit.json(),"invalid geometry cannot enter native history");
            editor_->undo();
            check(outputGeometry_->json()==geometryBefore.json()&&revision_==historyStart&&snapshot_==historySnapshot&&playback_.position()==historyPosition&&editor_->document()->isRedoAvailable(),"paint geometry undo restores state without rebuild or seek");
            editor_->redo();
            check(outputGeometry_->json()==paintEdit.json()&&revision_==historyStart&&snapshot_==historySnapshot&&playback_.position()==historyPosition,"paint geometry redo restores state without rebuild or seek");
            auto layoutEdit=paintEdit;layoutEdit.marginLeft=800;layoutEdit.canvasHeight=900;
            check(setOutputGeometry(layoutEdit)&&revision_==historyStart+1&&waitLayout()&&renderReady()&&snapshot_->input.outputGeometry->json()==layoutEdit.json(),"layout geometry edit publishes one generation");
            auto beforeUndoLayout=revision_;editor_->undo();
            check(revision_==beforeUndoLayout+1&&waitLayout()&&renderReady()&&outputGeometry_->json()==paintEdit.json()&&snapshot_->input.outputGeometry->json()==paintEdit.json(),"layout geometry undo publishes exactly one generation");
            auto beforeRedoLayout=revision_;editor_->redo();
            check(revision_==beforeRedoLayout+1&&waitLayout()&&renderReady()&&outputGeometry_->json()==layoutEdit.json(),"layout geometry redo publishes exactly one generation");
            QTextCursor tc(editor_->document());tc.movePosition(QTextCursor::End);tc.insertText(QStringLiteral("history"));
            check(waitLayout()&&editor_->toPlainText()==textBefore+QStringLiteral("history"),"text edit follows geometry history");
            editor_->undo();check(waitLayout()&&editor_->toPlainText()==textBefore&&outputGeometry_->json()==layoutEdit.json(),"text undo leaves geometry history intact");
            editor_->undo();check(waitLayout()&&outputGeometry_->json()==paintEdit.json()&&editor_->toPlainText()==textBefore,"interleaved geometry undo restores earlier geometry");
            editor_->undo();check(outputGeometry_->json()==geometryBefore.json()&&editor_->document()->isRedoAvailable(),"interleaved paint undo restores original geometry");
            editor_->document()->clearUndoRedoStacks();editor_->document()->setModified(false);
            log<<"OUTPUT_GEOMETRY_HISTORY_PASS paint_only=1 native_history=1 storage=classic\n";log.flush();
            // Real controls feed the same validated native history path.
            {
                int commits=0;std::optional<QSize> monitorSize=QSize(2560,1080);
                GeometryControls controls(*outputGeometry_,[&](const output::Geometry &v){++commits;return setOutputGeometry(v);},[&]{return monitorSize;});
                auto ratio=controls.findChild<QComboBox*>("geometryRatio");
                auto rw=controls.findChild<QSpinBox*>("geometryRatioWidth"),rh=controls.findChild<QSpinBox*>("geometryRatioHeight");
                auto margin=controls.findChild<QDoubleSpinBox*>("geometryMarginLeft");
                auto start=controls.findChild<QComboBox*>("geometryStartMode");
                auto startPos=controls.findChild<QDoubleSpinBox*>("geometryStartPosition");
                auto leadColor=controls.findChild<QLineEdit*>("geometryLeadColor");
                auto thickness=controls.findChild<QDoubleSpinBox*>("geometryLeadThickness");
                auto status=controls.findChild<QLabel*>("geometryValidation");
                auto effective=controls.findChild<QLabel*>("geometryEffective");
                auto monitorButton=controls.findChild<QPushButton*>("geometryMonitorRatio");
                check(ratio&&rw&&rh&&margin&&start&&startPos&&leadColor&&thickness&&status&&effective&&monitorButton&&commits==0,"geometry controls initialize without changing document");
                ratio->setCurrentIndex(ratio->findData(1707));
                check(commits==1&&outputGeometry_->canvasHeight==1707&&waitLayout()&&effective->text().contains("1707")&&!rw->isEnabled(),"portrait preset commits real geometry once");
                margin->setValue(12.34);
                check(commits==2&&outputGeometry_->marginLeft==1234&&waitLayout(),"percentage widget exact basis points");
                start->setCurrentIndex(start->findData("lead"));
                check(!startPos->isEnabled()&&outputGeometry_->startMode=="lead"&&waitLayout(),"linked start disables custom field");
                start->setCurrentIndex(start->findData("custom"));startPos->setValue(111.11);
                check(startPos->isEnabled()&&outputGeometry_->startMode=="custom"&&outputGeometry_->startPosition==11111&&waitLayout(),"custom start supports below canvas");
                auto oldColor=outputGeometry_->leadColor;auto beforeInvalid=commits;
                leadColor->setText("invalid");QMetaObject::invokeMethod(leadColor,"editingFinished",Qt::DirectConnection);
                check(commits==beforeInvalid&&outputGeometry_->leadColor==oldColor&&!status->text().isEmpty(),"invalid color leaves live geometry untouched");
                auto beforePaint=revision_;leadColor->setText("#123456");QMetaObject::invokeMethod(leadColor,"editingFinished",Qt::DirectConnection);
                check(commits==beforeInvalid+1&&outputGeometry_->leadColor=="#FF123456"&&revision_==beforePaint,"valid color is paint-only native edit");
                beforeInvalid=commits;auto oldThickness=outputGeometry_->leadThicknessHalfPx;thickness->setValue(1.2);
                check(commits==beforeInvalid&&outputGeometry_->leadThicknessHalfPx==oldThickness,"non-half-pixel thickness rejected");
                thickness->setValue(2.5);
                check(outputGeometry_->leadThicknessHalfPx==5&&revision_==beforePaint,"half-pixel thickness accepted without layout");
                monitorButton->click();
                check(outputGeometry_->canvasHeight==405&&rw->isEnabled()&&rw->value()==2560&&rh->value()==1080&&waitLayout(),"explicit monitor ratio uses supplied dimensions");
                beforeInvalid=commits;monitorSize.reset();monitorButton->click();
                check(commits==beforeInvalid&&outputGeometry_->canvasHeight==405,"missing monitor ratio does not change document");
                rw->setValue(1);rh->setValue(8192);QMetaObject::invokeMethod(rh,"editingFinished",Qt::DirectConnection);
                check(commits==beforeInvalid&&outputGeometry_->canvasHeight==405,"unrepresentable custom ratio rejected");
                rw->setValue(4);rh->setValue(3);QMetaObject::invokeMethod(rh,"editingFinished",Qt::DirectConnection);
                check(outputGeometry_->canvasHeight==720&&waitLayout()&&effective->text().contains("720"),"valid custom ratio recovers after invalid input");
                editor_->undo();check(waitLayout()&&outputGeometry_->canvasHeight==405,"UI edit uses native undo history");
            }
            editor_->document()->clearUndoRedoStacks();editor_->document()->setModified(false);
            log<<"OUTPUT_GEOMETRY_CONTROLS_PASS validated_live=1 activation=gated\n";log.flush();
            check(applyOutputGeometry(std::nullopt)&&waitLayout()&&renderReady()&&!snapshot_->input.outputGeometry&&snapshot_->height==540&&snapshot_->margin==60,"classic layout restored before leaving internal geometry test");
            stopOutput();playback_.pause();
            log<<"OUTPUT_GEOMETRY_SURFACE_PASS actual_windows=2 paint_only=1 storage=classic\n";log.flush();
        }

        // Exercise the same actual file, document and asynchronous recovery
        // controller in explicit v2 mode before enabling ordinary launches.
        {
            QTemporaryDir box;check(box.isValid(),"geometry lifecycle private sandbox");
            check(!recovery_&&!recoveryJob_.valid(),"geometry mode starts without prior recovery writer");
            storageSchema_=txt::OutputSchema::Geometry;
            const auto schema=storageSchema_;
            txt::Script fixture;fixture.text=QStringLiteral("송출 설정 ABC\n\n끝 😀");fixture.settings=txt::defaultSettings(schema);
            fixture.characterRuns={{0,2,QJsonObject{{"foreground","#FFFF3333"}}}};
            output::Geometry g;g.canvasHeight=720;g.marginLeft=1200;g.marginRight=2300;
            g.marginTop=1000;g.marginBottom=500;g.leadPosition=3500;g.leadVisible=false;
            g.leadColor="#FF123456";g.leadOpacity=80;g.leadThicknessHalfPx=7;g.startMode="custom";g.startPosition=8000;g.endMode="top";
            fixture.settings->insert("output",g.json());
            check(replaceDraft(fixture,true,allow,why)&&waitLayout()&&outputGeometry_&&outputGeometry_->json()==g.json()&&!toggle("lead")->isChecked(),"v2 draft installs geometry and quick visibility");
            const auto path=box.filePath("native-v3.txt"),exportPath=box.filePath("plain.txt");
            check(persistObserved(txt::readFile(path).stamp,false,why)&&!dirtyCurrent(),"actual Save As persists editable v3 and clean state");
            const auto saved=txt::readFile(path);const auto savedDigest=scriptDigest();
            const auto decoded=decodeCurrentFile(saved.bytes);
            check(decoded.kind==txt::Kind::Native&&decoded.script.text==fixture.text&&decoded.script.settings->value("output").toObject()==g.json()&&decoded.script.characterRuns.size()==1&&txt::decodeEditable(saved.bytes).kind==txt::Kind::Native&&txt::decodeExternal(saved.bytes).kind==txt::Kind::Error,"v3 on-disk text style and geometry strict roundtrip");
            toggle("lead")->setChecked(true);
            check(dirtyCurrent()&&outputGeometry_->leadVisible&&scriptDigest()!=savedDigest,"visibility-only change participates in dirty digest");
            editor_->undo();
            check(!dirtyCurrent()&&!toggle("lead")->isChecked()&&outputGeometry_->json()==g.json()&&scriptDigest()==savedDigest,"undo restores exact saved geometry and clean state");
            editor_->redo();
            check(dirtyCurrent()&&toggle("lead")->isChecked()&&outputGeometry_->leadVisible,"redo marks portable geometry dirty");
            const auto beforeExport=scriptDigest();
            check(persistObserved(txt::readFile(exportPath).stamp,true,why)&&txt::readFile(exportPath).bytes==fixture.text.toUtf8()&&scriptDigest()==beforeExport&&dirtyCurrent(),"pure export leaves geometry and dirty state intact");
            check(!loadObserved(saved,decoded,false,deny,why)&&scriptDigest()==beforeExport&&dirtyCurrent(),"cancel v2 reopen preserves geometry edit");
            check(loadObserved(saved,decoded,false,allow,why)&&waitLayout()&&!dirtyCurrent()&&outputGeometry_->json()==g.json()&&!toggle("lead")->isChecked()&&scriptDigest()==savedDigest,"v2 reopen restores exact geometry and clean history");
            auto bad=decoded;auto badG=g;badG.canvasHeight=1;bad.script.settings->insert("output",badG.json());
            const auto *oldDoc=editor_->document();int prompts=0;
            check(!loadObserved(saved,bad,false,[&]{++prompts;return true;},why)&&prompts==0&&editor_->document()==oldDoc&&scriptDigest()==savedDigest,"invalid geometry preflight before confirmation and mutation");

            // Native files are written as editable V3 while the clean digest and
            // recovery continue using canonical V2. Exercise the real open/save
            // controller with private paths, bypassing only the platform picker.
            const auto canonicalBefore=txt::encode(captureCurrentScript().script,true,schema);
            check(canonicalBefore.ok()&&QCryptographicHash::hash(canonicalBefore.bytes,QCryptographicHash::Sha256)==savedDigest&&saved.bytes!=canonicalBefore.bytes,"external v3 bytes separated from canonical clean digest");
            const auto v2Path=box.filePath("old-native-v2.txt");
            check(txt::writeFileAtomic(txt::readFile(v2Path).stamp,canonicalBefore.bytes).ok()&&openFilePath(v2Path)&&waitLayout()&&!dirtyCurrent()&&scriptDigest()==savedDigest&&txt::readFile(v2Path).bytes==canonicalBefore.bytes,"actual open reads existing v2 without rewriting original");
            auto manualBytes=saved.bytes;
            const auto oldMargin=QStringLiteral("왼쪽 여백 (%) = 12.00").toUtf8();
            const auto newMargin=QStringLiteral("왼쪽 여백 (%) = 15.25").toUtf8();
            check(manualBytes.count(oldMargin)==1,"editable manual margin fixture");
            manualBytes.replace(oldMargin,newMargin);
            const auto manualPath=box.filePath("notepad-edited.txt");
            check(txt::writeFileAtomic(txt::readFile(manualPath).stamp,manualBytes).ok()&&openFilePath(manualPath)&&waitLayout()&&!dirtyCurrent()&&outputGeometry_->marginLeft==1525&&editor_->toPlainText()==fixture.text,"actual open applies Notepad settings");
            const auto editedCapture=captureCurrentScript();
            check(editedCapture.ok()&&editedCapture.script.characterRuns.size()==1&&editedCapture.script.characterRuns.front().style.value("foreground")=="#FFFF3333","manual settings edit retains partial formatting");
            check(txt::readFile(manualPath).bytes==manualBytes&&saveFile()&&!dirtyCurrent()&&txt::decodeEditable(txt::readFile(manualPath).bytes).script.settings->value("output").toObject().value("marginLeft").toInt()==1525,"actual Save writes editable file and remains clean");
            const auto beforeBody=scriptDigest();const auto beforeBodyPath=activeFile_->path;
            const auto bodyPath=box.filePath("body-edited.txt");const auto bodyBytes=QByteArray("changed\n")+saved.bytes;
            check(txt::writeFileAtomic(txt::readFile(bodyPath).stamp,bodyBytes).ok(),"manual body edit fixture");
            const auto beforeBodyStamp=*activeFile_;
            const auto beforeManualDisk=txt::readFile(manualPath).bytes;
            const auto *beforeBodyDoc=editor_->document();
            const auto beforeBodyUndo=editor_->document()->availableUndoSteps();
            const auto beforeBodyRedo=editor_->document()->availableRedoSteps();
            const auto beforeBodyClean=cleanDigest_;
            const auto beforeBodyRevision=revision_;
            bool reviewSeen=false,reviewText=false,reviewSafe=false,noClicked=false,yesSeen=false,yesClicked=false;
            QTimer::singleShot(0,this,[&]{if(auto *review=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){
                reviewSeen=review->objectName()=="txtImportReview";
                reviewText=review->text().contains(QStringLiteral("부분 서식"))&&review->text().contains(QStringLiteral("문단 서식"))&&review->text().contains(QStringLiteral("다른 이름으로 저장"));
                reviewSafe=review->defaultButton()==review->button(QMessageBox::No)&&review->escapeButton()==review->button(QMessageBox::No);
                if(auto *no=review->button(QMessageBox::No)){noClicked=true;no->click();}else review->reject();
            }});
            const bool cancelReturned=!openFilePath(bodyPath);
            const bool digestKept=scriptDigest()==beforeBody&&cleanDigest_==beforeBodyClean&&!dirtyCurrent();
            const bool pathKept=activeFile_&&activeFile_->path==beforeBodyPath&&txt::sameStamp(beforeBodyStamp,*activeFile_);
            const bool sourceKept=txt::readFile(bodyPath).bytes==bodyBytes&&txt::readFile(manualPath).bytes==beforeManualDisk;
            const bool historyKept=editor_->document()==beforeBodyDoc&&editor_->document()->availableUndoSteps()==beforeBodyUndo&&editor_->document()->availableRedoSteps()==beforeBodyRedo&&revision_==beforeBodyRevision;
            log<<"TXT_IMPORT_CANCEL_DIAGNOSTICS seen="<<reviewSeen<<" text="<<reviewText<<" safe="<<reviewSafe<<" clicked="<<noClicked<<" returned="<<cancelReturned<<" digest="<<digestKept<<" path="<<pathKept<<" source="<<sourceKept<<" history="<<historyKept<<"\n";log.flush();
            check(reviewSeen&&reviewText&&reviewSafe&&noClicked,"actual body edit review presents warning and safe default");
            check(cancelReturned&&digestKept&&pathKept&&sourceKept&&historyKept,"body edit review cancel preserves live document and source");
            QTimer::singleShot(0,this,[&]{if(auto *review=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){
                yesSeen=review->objectName()=="txtImportReview"&&review->text().contains(QStringLiteral("부분 서식"));
                if(yesSeen){if(auto *yes=review->button(QMessageBox::Yes)){yesClicked=true;yes->click();}else review->reject();}else review->reject();
            }});
            const bool bodyLoaded=openFilePath(bodyPath);
            log<<"TXT_IMPORT_CONFIRM_DIAGNOSTICS seen="<<yesSeen<<" clicked="<<yesClicked<<" loaded="<<bodyLoaded<<"\n";log.flush();
            check(yesSeen&&yesClicked&&bodyLoaded&&waitLayout()&&sourceProtected_&&editor_->toPlainText()==QStringLiteral("changed\n")+fixture.text&&outputGeometry_->json()==g.json(),"body edit review confirms protected global-only import");
            const auto bodyCapture=captureCurrentScript();
            check(bodyCapture.ok()&&bodyCapture.script.characterRuns.isEmpty()&&!persistObserved(*activeFile_,false,why)&&txt::readFile(bodyPath).bytes==bodyBytes,"stale partial style discarded and edited source protected");
            check(openFilePath(path)&&waitLayout()&&!dirtyCurrent()&&scriptDigest()==savedDigest&&outputGeometry_->json()==g.json(),"actual v3 reopen restores canonical clean state");
            log<<"EDITABLE_TXT_LIVE_PASS save=1 open=1 manual=1 old_v2=1 body_review=1 canonical=1\n";log.flush();

            const auto plainRead=txt::readFile(exportPath);
            check(loadObserved(plainRead,decodeCurrentFile(plainRead.bytes),true,allow,why)&&waitLayout()&&outputGeometry_->json()==g.json()&&sourceProtected_,"plain import retains current geometry with original protection");
            check(!persistObserved(plainRead.stamp,false,why)&&txt::readFile(exportPath).bytes==fixture.text.toUtf8(),"plain original remains protected in geometry mode");
            txt::Script classic;classic.text=QStringLiteral("이전 대본");classic.settings=txt::defaultSettings();
            const auto oldBytes=txt::encode(classic,true);
            const auto oldPath=box.filePath("native-v1.txt");
            check(oldBytes.ok()&&txt::writeFileAtomic(txt::readFile(oldPath).stamp,oldBytes.bytes).ok(),"native v1 file fixture");
            const auto oldRead=txt::readFile(oldPath);
            check(loadObserved(oldRead,decodeCurrentFile(oldRead.bytes),false,allow,why)&&waitLayout()&&outputGeometry_->json()==output::Geometry{}.json()&&toggle("lead")->isChecked()&&!dirtyCurrent()&&txt::readFile(oldPath).bytes==oldBytes.bytes,"v1 reopen uses historical defaults without touching disk");
            check(loadObserved(saved,decoded,false,allow,why)&&waitLayout(),"reload v2 before checkpoint");
            // Exercise the actual modal environment settings entry, not just
            // an independently constructed widget. All edits use native history.
            bool dialogSeen=false,dialogChanged=false,monitorRatioChecked=false;
            QTimer::singleShot(0,this,[&]{
                auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!dialog||dialog->objectName()!="productSettingsDialog"){if(dialog)dialog->reject();return;}
                auto *controls=dialog->findChild<QWidget*>("productGeometryControls");
                dialogSeen=controls&&geometrySettingsOpen_;
                if(controls){
                    auto *opacity=controls->findChild<QSpinBox*>("geometryLeadOpacity");
                    if(opacity){opacity->setValue(41);dialogChanged=outputGeometry_&&outputGeometry_->leadOpacity==41;}
                    const auto size=selectedMonitorRatio();
                    auto *monitor=controls->findChild<QPushButton*>("geometryMonitorRatio");
                    if(size&&monitor){
                        const auto height=output::Geometry::heightForRatio(size->width(),size->height());
                        monitor->click();monitorRatioChecked=height&&outputGeometry_&&outputGeometry_->canvasHeight==*height;
                    }
                }
                dialog->reject();
            });
            showProductSettings();
            check(dialogSeen&&dialogChanged&&monitorRatioChecked&&!geometrySettingsOpen_&&dirtyCurrent()&&waitLayout(),"actual settings modal commits geometry and resolved monitor ratio");
            check(loadObserved(saved,decoded,false,allow,why)&&waitLayout()&&outputGeometry_->json()==g.json(),"reopen after actual settings restores saved geometry");
            const auto recoveryDir=box.filePath("recovery");
            check(attachRecovery(recoveryDir,[](const txt::RecoveryRead &){return RecoveryChoice::Cancel;},why,10000),"geometry live recovery attaches isolated store");
            recoveryTimer_.stop();
            auto changed=g;changed.leadOpacity=31;
            const auto previousRevision=recoveryRevision_;
            check(setOutputGeometry(changed)&&dirtyCurrent()&&recoveryRevision_>previousRevision&&checkpointRecovery(),"geometry-only edit launches real async checkpoint");
            finishRecovery(true);
            const auto rr=recovery_->read();const auto rd=txt::decode(rr.draft.nativeBytes,false,txt::TextEncoding::Unicode,schema);
            check(rr.state==txt::RecoveryState::Ready&&rd.kind==txt::Kind::Native&&txt::decodeEditable(rr.draft.nativeBytes).kind==txt::Kind::Error&&rd.script.settings->value("output").toObject()==changed.json()&&rr.draft.sourceHint==saved.stamp.path&&txt::readFile(path).bytes==saved.bytes,"geometry-only checkpoint persists exact settings separately from original");
            recovery_.reset();recoveryRoot_.clear();
            check(attachRecovery(recoveryDir,[](const txt::RecoveryRead &){return RecoveryChoice::Restore;},why,10000)&&waitLayout()&&outputGeometry_->json()==changed.json()&&dirtyCurrent()&&sourceProtected_&&!activeFile_&&playback_.mode()==Playback::Mode::Paused&&!output_->isVisible(),"restore geometry as protected paused draft without output start");
            recoveryTimer_.stop();
            check(!persistObserved(saved.stamp,false,why)&&txt::readFile(path).bytes==saved.bytes,"restored geometry cannot overwrite original hint");
            const auto recoveredPath=box.filePath("recovered.txt");
            check(persistObserved(txt::readFile(recoveredPath).stamp,false,why)&&!dirtyCurrent()&&recovery_->read().state==txt::RecoveryState::Missing&&decodeCurrentFile(txt::readFile(recoveredPath).bytes).script.settings->value("output").toObject()==changed.json(),"restored Save As keeps geometry and clears checkpoint");
            auto dirtyGeometry=changed;dirtyGeometry.leadOpacity=32;
            check(setOutputGeometry(dirtyGeometry)&&checkpointRecovery(),"second geometry checkpoint launches");
            finishRecovery(true);
            check(recovery_->read().state==txt::RecoveryState::Ready,"second geometry checkpoint ready");
            editor_->undo();
            check(!dirtyCurrent()&&checkpointRecovery(),"geometry undo to saved point launches cleanup");
            finishRecovery(true);
            check(recovery_->read().state==txt::RecoveryState::Missing&&txt::readFile(path).bytes==saved.bytes,"clean geometry undo clears only recovery slot");
            recovery_.reset();recoveryRoot_.clear();
            // Finish in an ordinary clean in-memory draft, no sandbox binding.
            storageSchema_=txt::OutputSchema::Classic;
            check(applyOutputGeometry(std::nullopt)&&replaceDraft(txt::Script{},false,allow,why)&&waitLayout(),"classic test mode restored after geometry lifecycle");
            log<<"OUTPUT_GEOMETRY_LIFECYCLE_PASS native_v2=1 geometry_recovery=1 activation=gated\n";log.flush();
        }

        // PHASE06-02D4A: same live geometry controller and native v2 file
        // path with a 100k mixed-style document, actual two-window pixels,
        // operation-specific timing and recovery during playback.
        {
            QTemporaryDir perf;check(perf.isValid()&&!recovery_&&!recoveryJob_.valid(),"geometry performance isolated sandbox");
            storageSchema_=txt::OutputSchema::Geometry;
            const auto schema=storageSchema_;
            txt::Script fixture;fixture.settings=txt::defaultSettings(schema);fixture.text=text;
            int lineStart=0,lines=0;
            while(lineStart<fixture.text.size()){
                const int nl=int(fixture.text.indexOf(u'\n',lineStart));
                const int lineEnd=nl<0?int(fixture.text.size()):nl;
                if(lineEnd-lineStart>=4&&lines++%20==0)fixture.characterRuns.append({lineStart,3,QJsonObject{{"foreground","#FFFF3333"},{"weight",700}}});
                if(nl<0)break;lineStart=nl+1;
            }
            output::Geometry g;g.canvasHeight=720;g.marginLeft=1250;g.marginRight=1750;
            g.marginTop=1000;g.marginBottom=1000;g.leadPosition=4000;g.startMode="lead";
            fixture.settings->insert("output",g.json());
            toggle("mirror")->setChecked(false);toggle("mirrorY")->setChecked(false);toggle("enter")->setChecked(false);
            QElapsedTimer op;op.start();
            check(fixture.text.size()>=100000&&!fixture.characterRuns.isEmpty()&&replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady(),"100k v2 geometry mixed document renders both real windows");
            log<<"GEOMETRY_PERF operation=initial units="<<fixture.text.size()<<" style_runs="<<fixture.characterRuns.size()<<" capture_ms="<<captureMs_<<" worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" actual_lanes="<<snapshot_->parallelLanes<<" parallel_batches="<<snapshot_->parallelBatches<<" batch_blocks="<<snapshot_->parallelBatchBlocks<<" elapsed_ms="<<op.nsecsElapsed()/1e6<<"\n";log.flush();
            playback_.pause();const auto anchor=snapshot_->input.blocks[100].offset;
            playback_.seek(snapshot_->positionFor(anchor)+snapshot_->rowHeightFor(anchor)*.25);refreshDisplay();
            const auto bothPixels=[&]{
                return displaySnapshot_&&displaySnapshot_->generation==revision_&&preview_->renderedGeneration()==revision_&&outSurface_&&outSurface_->renderedGeneration()==revision_&&probe(previewWindow_,preview_,displayPosition_).ok()&&probe(output_.get(),outSurface_,displayPosition_).ok();
            };
            check(until(bothPixels),"100k configured middle viewport actual glyph pixels");
            auto measureGeometry=[&](const char *name,const output::Geometry &next,bool reuse){
                const auto prior=snapshot_;const auto pos=playback_.position();const auto rev=revision_;
                QElapsedTimer cost;cost.start();const bool applied=setOutputGeometry(next);
                const double foreground=cost.nsecsElapsed()/1e6;
                const bool pixels=until(bothPixels,30000);const double pixelsMs=cost.nsecsElapsed()/1e6;
                const bool ready=waitLayout()&&renderReady();
                log<<"GEOMETRY_PERF operation="<<name<<" foreground_ms="<<foreground<<" capture_ms="<<captureMs_<<" first_viewport_ms="<<firstViewportMs_<<" observed_pixels_ms="<<pixelsMs<<" worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" reused="<<(snapshot_?snapshot_->reusedBlocks:0)<<" actual_lanes="<<(snapshot_?snapshot_->parallelLanes:0)<<" parallel_batches="<<(snapshot_?snapshot_->parallelBatches:0)<<" batch_blocks="<<(snapshot_?snapshot_->parallelBatchBlocks:0)<<" holds="<<viewportHolds_<<" max_hold_ms="<<viewportHoldMs_<<"\n";log.flush();
                check(applied&&pixels&&ready&&revision_==rev+1&&snapshot_->input.outputGeometry->json()==next.json(),"geometry change publishes one latest generation and both real pixels");
                check(std::abs(playback_.position()-remapPosition(*prior,*snapshot_,pos,{}))<.01,"geometry change preserves logical reading anchor");
                if(reuse)check(snapshot_->reusedBlocks==snapshot_->input.blocks.size()&&snapshot_->compressedBytes==prior->compressedBytes,"vertical geometry preserves all exact raster blocks");
            };
            auto vertical=g;vertical.canvasHeight=768;vertical.marginTop=1500;vertical.leadPosition=4500;
            measureGeometry("vertical",vertical,true);
            auto horizontal=vertical;horizontal.marginLeft=2000;horizontal.marginRight=1000;
            measureGeometry("horizontal",horizontal,false);
            auto painted=horizontal;painted.leadColor="#FF22AA66";painted.leadOpacity=75;painted.leadThicknessHalfPx=5;
            const auto rev=revision_;const auto snap=snapshot_;const auto pos=playback_.position();const auto serial=outSurface_->renderSerial();
            op.restart();const bool changed=setOutputGeometry(painted);const double paintForeground=op.nsecsElapsed()/1e6;
            const bool paintedFrame=until([&]{return outSurface_->renderSerial()>serial&&bothPixels();});
            log<<"GEOMETRY_PERF operation=paint foreground_ms="<<paintForeground<<" observed_pixels_ms="<<op.nsecsElapsed()/1e6<<"\n";log.flush();
            check(changed&&paintedFrame&&revision_==rev&&snapshot_==snap&&playback_.position()==pos&&!worker_.busy(),"100k paint edit never rebuilds or seeks");
            // Measure real one-character edit with configured geometry.
            QTextCursor edit(editor_->document());edit.setPosition(0);op.restart();edit.insertText("X");
            const double editForeground=op.nsecsElapsed()/1e6;
            const bool editPixels=until(bothPixels,30000);const double editPixelsMs=op.nsecsElapsed()/1e6;
            check(editPixels&&waitLayout()&&renderReady()&&snapshot_->reusedBlocks>=snapshot_->input.blocks.size()-2&&editor_->toPlainText()=="X"+fixture.text,"100k configured single-character edit preserves incremental reuse");
            log<<"GEOMETRY_PERF operation=single_char foreground_ms="<<editForeground<<" capture_ms="<<captureMs_<<" observed_pixels_ms="<<editPixelsMs<<" worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" reused="<<snapshot_->reusedBlocks<<"\n";log.flush();
            const auto file=perf.filePath("geometry-large.txt");
            check(persistObserved(txt::readFile(file).stamp,false,why)&&!dirtyCurrent(),"100k configured editable v3 save");
            const auto saved=txt::readFile(file);const auto decoded=decodeCurrentFile(saved.bytes);
            check(decoded.kind==txt::Kind::Native&&decoded.script.settings->value("output").toObject()==painted.json()&&decoded.script.text==editor_->toPlainText(),"100k saved portable geometry and exact text");
            const auto savedDigest=scriptDigest();
            check(loadObserved(saved,decoded,false,allow,why)&&waitLayout()&&renderReady()&&scriptDigest()==savedDigest&&outputGeometry_->json()==painted.json(),"100k editable file canonical digest roundtrip both native windows");
            playback_.seek(snapshot_->positionFor(snapshot_->input.blocks[100].offset));refreshDisplay();
            check(until(bothPixels),"100k restored actual glyph pixels both surfaces");
            check(attachRecovery(perf.filePath("recovery"),[](const txt::RecoveryRead &){return RecoveryChoice::Cancel;},why,10000),"100k v2 recovery store attached");
            recoveryTimer_.stop();
            for(bool follow:{false,true}){
                auto value=*outputGeometry_;value.leadOpacity=follow?62:61;
                check(setOutputGeometry(value),"geometry-only dirty edit before playback checkpoint");
                followEditorToggle_->setChecked(follow);playback_.setSpeed(10);playback_.toggle();
                until([]{return false;},250);previewMeter_->reset();outputMeter_->reset();timing_=TickTiming{};
                const auto startPos=playback_.position();const auto generation=revision_;const auto writes=recoveryWrites_;
                recoveryTimer_.start(250);const bool wrote=until([&]{return recoveryWrites_>writes;},10000);
                recoveryTimer_.stop();until([]{return false;},750);
                const auto p=previewMeter_->read(),o=outputMeter_->read();
                log<<"GEOMETRY_RECOVERY_PERF follow="<<int(follow)<<" gui_capture_ms="<<recoveryCaptureMs_<<" worker_encode_ms="<<recoveryEncodeMs_<<" validate_io_ms="<<recoveryIoMs_<<" total_ms="<<recoveryTotalMs_<<" max_gap_ms="<<timing_.maxGap<<" playing_long_gaps="<<timing_.playingGaps<<" preview_fps="<<p.fps<<" output_fps="<<o.fps<<" preview_p95_ms="<<p.p95<<" output_p95_ms="<<o.p95<<"\n";log.flush();
                check(wrote&&p.samples>0&&o.samples>0&&playback_.mode()==Playback::Mode::Forward&&playback_.position()>startPos&&revision_==generation,"geometry checkpoint preserves live playback and frame callbacks");
                playback_.pause();finishRecovery(true);
                const auto rr=recovery_->read();const auto restored=decodeCurrentFile(rr.draft.nativeBytes);
                check(rr.state==txt::RecoveryState::Ready&&restored.kind==txt::Kind::Native&&restored.script.settings->value("output").toObject()==value.json()&&restored.script.text==editor_->toPlainText()&&txt::readFile(file).bytes==saved.bytes,"100k geometry-only checkpoint exact and original protected");
            }
            check(replaceDraft(txt::Script{},false,allow,why)&&recovery_->read().state==txt::RecoveryState::Missing,"geometry performance teardown clears isolated checkpoint");
            recoveryTimer_.stop();recovery_.reset();recoveryRoot_.clear();stopOutput();playback_.pause();
            storageSchema_=txt::OutputSchema::Classic;
            check(applyOutputGeometry(std::nullopt)&&waitLayout(),"classic mode restored after v2 performance trial");
            log<<"OUTPUT_GEOMETRY_PERFORMANCE_EVIDENCE_PASS units="<<fixture.text.size()<<" physical_gate=pending timing_targets=review\n";log.flush();
        }

        // Actual marker paint in both native scene graphs, without reflow.
        {
            txt::Script fixture;fixture.text=QStringLiteral("#123\nABC #42 DEF\n마지막 ABC");
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady(),"marker fixture both native surfaces");
            toggle("lead")->setChecked(false);toggle("enter")->setChecked(false);toggle("mirror")->setChecked(false);toggle("mirrorY")->setChecked(false);
            playback_.pause();playback_.seek(0);refreshDisplay();
            const auto shared=snapshot_;const auto digest=scriptDigest();const auto pos=playback_.position();
            const auto row=shared->spans.front().first;
            check(shared->rows[row].blank&&shared->rows[row].markerLabels=="#123"&&shared->input.zeroWidthMarkers&&shared->markerBytes==0,
                "shared zero-width snapshot contains marker annotation without body raster");
            const auto brightInRow=[&](QQuickWindow *w,Surface *surface,int index){
                const auto image=w->grabWindow().convertToFormat(QImage::Format_RGB32);
                const auto rect=surface->canvasRect();if(image.isNull()||rect.isEmpty())return -1;
                const auto &r=shared->rows[index];const double scale=rect.height()/shared->height;
                const double sy=image.height()/surface->height(),sx=image.width()/surface->width();
                const int top=std::max(0,int(std::ceil((rect.top()+(r.y+shared->shiftAt(pos))*scale)*sy)));
                const int bottom=std::min(image.height(),int(std::floor((rect.top()+(r.y+shared->shiftAt(pos)+r.height)*scale)*sy)));
                const int left=std::max(0,int(std::ceil(rect.left()*sx))),right=std::min(image.width(),int(std::floor(rect.right()*sx)));
                int count=0;for(int y=top;y<bottom;++y){const auto *p=reinterpret_cast<const QRgb*>(image.constScanLine(y));for(int x=left;x<right;++x)if(std::max({qRed(p[x]),qGreen(p[x]),qBlue(p[x])})>100)++count;}
                return count;
            };
            check(until([&]{return preview_->renderedCues()>0&&outSurface_->renderedCues()==0&&brightInRow(previewWindow_,preview_,row)>0&&brightInRow(output_.get(),outSurface_,row)==0;}),"actual preview marker-only glyphs visible and output pixels absent");
            const auto beforeToggle=outSurface_->renderSerial();
            outSurface_->setHideMarkers(false);
            check(until([&]{return outSurface_->renderSerial()>beforeToggle&&outSurface_->renderedCues()>0&&brightInRow(output_.get(),outSurface_,row)>0;}),"same output scene can show marker paint without rebuilding");
            const auto shownSerial=outSurface_->renderSerial();outSurface_->setHideMarkers(true);
            check(until([&]{return outSurface_->renderSerial()>shownSerial&&brightInRow(output_.get(),outSurface_,row)==0;})&&snapshot_==shared&&playback_.position()==pos&&!worker_.busy(),"return to hidden paint retains geometry and marker-free pixels");
            const auto inlineRow=shared->spans[1].first;
            // Move the inline row to the visible start if necessary; use the
            // existing expected-pixel probe for the respective paint variant.
            playback_.seek(shared->markerPositionFor(shared->input.blocks[1].offset).value());refreshDisplay();
            check(until([&]{return probe(previewWindow_,preview_,displayPosition_).ok()&&probe(output_.get(),outSurface_,displayPosition_).ok();}),"inline marker output retains actual ordinary glyph pixels");
            check(shared->rows[inlineRow].markerLabels.contains("#42")&&snapshot_==shared&&scriptDigest()==digest&&editor_->toPlainText()==fixture.text,"marker visibility never reflows or changes stored source");
            stopOutput();check(startOutput()&&renderReady()&&snapshot_==shared,"reopened output uses same hidden snapshot");
            log<<"MARKER_SURFACE_PASS sparse_bytes="<<shared->markerBytes<<" total_cache="<<shared->compressedBytes<<" source_unchanged=1 shared_geometry=1\n";log.flush();
            stopOutput();
        }

        // Compare actual full native images before/after inserting a marker.
        // Hide annotations on both for the equality check, then show them
        // separately in the already-existing gutter.
        {
            txt::Script fixture;fixture.text=QStringLiteral("ABC DEF 한글\n")+QString(100,u'가')+QStringLiteral(" 끝");
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady(),"zero-width live pixel fixture");
            toggle("lead")->setChecked(false);toggle("enter")->setChecked(false);toggle("mirror")->setChecked(false);toggle("mirrorY")->setChecked(false);
            preview_->setHideMarkers(true);applyMarkerVisibility(false);
            for(const auto align:{Qt::AlignLeft,Qt::AlignHCenter,Qt::AlignRight}){
                QTextCursor cursor(editor_->document());cursor.select(QTextCursor::Document);QTextBlockFormat block;block.setAlignment(align);cursor.mergeBlockFormat(block);
                check(waitLayout(),"zero-width reference alignment ready");
                playback_.pause();playback_.seek(0);refreshDisplay();
                auto captureStable=[&](QImage &p,QImage &o){
                    QImage a,b;int stable=0;
                    return until([&]{
                        if(!snapshot_||displaySnapshot_!=snapshot_||preview_->renderedGeneration()!=snapshot_->generation||outSurface_->renderedGeneration()!=snapshot_->generation||
                           !probe(previewWindow_,preview_,0).ok()||!probe(output_.get(),outSurface_,0).ok())return false;
                        p=previewWindow_->grabWindow();o=output_->grabWindow();
                        if(p.isNull()||o.isNull())return false;
                        stable=(p==a&&o==b)?stable+1:1;a=p;b=o;return stable>=3;
                    },10000);
                };
                QImage p0,o0,p1,o1;check(captureStable(p0,o0),"marker-free reference actual pixels");
                const auto old=snapshot_;const auto source=editor_->toPlainText();
                check(insertMarkerAt("42",3,revision_)&&waitLayout(),"live marker insertion and layout");
                playback_.seek(0);refreshDisplay();
                check(captureStable(p1,o1)&&p0==p1&&o0==o1&&old->end==snapshot_->end,
                    "inserted hidden marker preserves exact actual preview and output pixels and scroll extent");
                check(editor_->toPlainText()!=source&&editor_->toPlainText().contains("#42")&&snapshot_->markerPositionFor(3).has_value(),
                    "live marker retains source and jump anchor");
                editor_->undo();check(waitLayout()&&editor_->toPlainText()==source,"live marker undo restores reference text");
            }
            check(insertMarkerAt("42",3,revision_)&&waitLayout(),"annotation fixture inserted");
            preview_->setHideMarkers(false);applyMarkerVisibility(true);playback_.seek(0);refreshDisplay();
            check(until([&]{return preview_->renderedCues()>0&&outSurface_->renderedCues()>0;}),"visible annotations render separately on both native surfaces");
            applyMarkerVisibility(false);check(until([&]{return outSurface_->renderedCues()==0&&preview_->renderedCues()>0;}),"hidden output removes only annotation");
            stopOutput();log<<"MARKER_ZERO_WIDTH_LIVE_PASS exact=1 alignments=3 source=1 jump=1 undo=1 visibility=1\n";log.flush();
        }

        // Operator keyboard cues: real dispatch, exact shared geometry,
        // no automatic resume or edits, distinct leading zeros and duplicates.
        {
            txt::Script fixture;fixture.text=QStringLiteral("시작 ABC\n")+QString(200,u'가')+
                QStringLiteral("\nABC #12 DEF\nABC #012 DEF\nABC #12 SECOND\n마지막 ABC\n")+QString(200,u'나');
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady(),"marker navigation fixture ready");
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"marker operator focus");
            auto send=[&](QObject *target,int code,Qt::KeyboardModifiers mods=Qt::NoModifier,bool repeat=false,const QString &value=QString()){
                QKeyEvent e(QEvent::KeyPress,code,mods,value,repeat);QCoreApplication::sendEvent(target,&e);
            };
            auto digits=[&](QObject *target,const QString &number,Qt::KeyboardModifiers mods=Qt::NoModifier){
                for(const auto c:number)send(target,Qt::Key_0+c.digitValue(),mods,false,QString(c));
            };
            const auto current=snapshot_;const auto rev=revision_;const auto digest=scriptDigest();const auto session=outputSession_;
            const auto first=fixture.text.indexOf("#12"),zero=fixture.text.indexOf("#012");
            for(int k:{Qt::Key_0,Qt::Key_9,Qt::Key_Return,Qt::Key_Enter}){
                auto collision=LineKeys{};collision.keys[0]=QKeySequence(k);check(!collision.valid(),"marker key reserved against line shortcut");
                collision.keys[0]=QKeySequence(QKeyCombination(Qt::KeypadModifier,Qt::Key(k)));check(!collision.valid(),"keypad marker key reserved");
            }
            playback_.seek(0);playback_.setSpeed(10);playback_.toggle();
            digits(this,"12");check(markerInput_.digits()=="12"&&playback_.mode()==Playback::Mode::Forward,"digits alone do not jump or pause");
            send(this,Qt::Key_Return);
            check(playback_.mode()==Playback::Mode::Paused&&playback_.position()==current->markerPositionFor(first).value()&&editor_->textCursor().position()==first&&markerNotice_->toolTip().contains(QStringLiteral("중복 2개")),"duplicate jump pauses and selects first exact source offset");
            check(until([&]{return displayPosition_==playback_.position()&&probe(previewWindow_,preview_,displayPosition_).ok()&&probe(output_.get(),outSurface_,displayPosition_).ok();}),"marker jump real preview and output glyph pixels");
            digits(output_.get(),"012",Qt::KeypadModifier);send(output_.get(),Qt::Key_Enter,Qt::KeypadModifier);
            check(playback_.position()==current->markerPositionFor(zero).value()&&editor_->textCursor().position()==zero&&markerNotice_->toolTip().contains("#012"),"keypad exact leading zero jump from output");
            const auto pos=playback_.position();
            digits(this,"999");send(this,Qt::Key_Return);
            check(playback_.position()==pos&&markerNotice_->toolTip().contains(QStringLiteral("없음")),"missing marker notice without jump");
            digits(output_.get(),"12");send(output_.get(),Qt::Key_Escape);
            check(!markerPending()&&output_->isVisible()&&playback_.position()==pos,"Escape cancels marker without closing output");
            digits(this,"1");send(this,Qt::Key_2,Qt::NoModifier,true,"2");
            check(markerInput_.digits()=="1","held digit ignored");
            check(until([&]{return !markerPending();},3500)&&markerNotice_->toolTip().contains(QStringLiteral("시간 초과"))&&playback_.position()==pos,"actual inactivity timeout cancels marker without jump");
            digits(this,QString(65,u'1'));digits(this,"12");send(this,Qt::Key_Return);
            check(!markerPending()&&playback_.position()==pos,"overflow rejects entire sequence including trailing valid digits");
            send(this,Qt::Key_1,Qt::ControlModifier,false,"1");check(!markerPending(),"modified numeric key not marker");
            check(snapshot_==current&&revision_==rev&&scriptDigest()==digest&&outputSession_==session,"navigation preserves layout revision source and session");
            // Actual text/IME input must never be intercepted.
            editorView_->focusEditor();select(0,0);send(editor_,Qt::Key_1,Qt::NoModifier,false,"1");send(editor_,Qt::Key_Return,Qt::NoModifier,false,"\r");
            QInputMethodEvent ime;ime.setCommitString(QStringLiteral("한"));QCoreApplication::sendEvent(editor_,&ime);
            check(!markerPending()&&editor_->toPlainText().startsWith(QStringLiteral("1\n한")),"editor digits Return and IME remain ordinary text");
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"operator focus restored after text input");
            check(waitLayout(),"edited marker layout ready");
            digits(this,"12");QTextCursor edit(editor_->document());edit.setPosition(0);edit.insertText("X");
            const auto stalePos=playback_.position();send(this,Qt::Key_Return);
            check(!markerPending()&&playback_.position()==stalePos&&markerNotice_->toolTip().contains(QStringLiteral("최신 대본")),"revision changed during input rejects stale jump");
            check(waitLayout(),"latest edited marker layout ready");
            const auto latest=editor_->toPlainText().indexOf("#12");
            digits(this,"12");send(this,Qt::Key_Return);
            check(editor_->textCursor().position()==latest&&playback_.position()==snapshot_->markerPositionFor(latest).value(),"re-enter after edit uses latest marker source");
            digits(this,"12");editorView_->focusEditor();
            check(!markerPending(),"focus change cancels pending marker");
            {
                QDialog modal(this);modal.setModal(true);modal.show();
                check(until([&]{return QApplication::activeModalWidget()==&modal;}),"marker modal active");
                digits(output_.get(),"12");send(output_.get(),Qt::Key_Return);
                check(!markerPending(),"modal blocks marker keyboard commands");modal.close();
            }
            activateWindow();setFocus();check(until([&]{return !editorView_->editingFocus();}),"marker focus after modal");
            digits(this,"12");
            check(replaceDraft(txt::Script{},false,allow,why)&&!markerPending()&&markerIndexRevision_==0&&waitLayout(),"replacement clears pending marker and cached index");
            stopOutput();
            log<<"MARKER_NAVIGATION_PASS exact_id=1 paused=1 duplicate_first=1 timeout=1 stale_guard=1 ime=1\n";log.flush();
        }

        // Marker management: real modal buttons, occurrence navigation, local
        // visibility persistence and actual native paint without document edits.
        {
            txt::Script fixture;fixture.text=QStringLiteral("ABC #12 첫 번째\n")+QString(150,u'가')+
                QStringLiteral("\nABC #12 두 번째\nABC #012 끝\n")+QString(150,u'나');
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady(),"marker management fixture ready");
            const auto base=scriptDigest();const auto original=editor_->toPlainText();
            select(0,3);bool insertSeen=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
                if(d&&d->objectName()=="markerInsertDialog"){insertSeen=true;d->setTextValue("007");d->accept();}
                else if(auto *other=qobject_cast<QDialog*>(QApplication::activeModalWidget()))other->reject();
            });
            button("insertMarker")->click();
            check(insertSeen&&editor_->toPlainText()==original.left(3)+"#007"+original.mid(3)&&waitLayout(),"actual insert button preserves selected text and leading zeros");
            editor_->undo();check(waitLayout()&&scriptDigest()==base&&editor_->toPlainText()==original,"marker insertion single native undo preserves exact source");
            editor_->redo();check(waitLayout()&&editor_->toPlainText().contains("#007"),"marker insertion native redo");
            editor_->undo();check(waitLayout()&&scriptDigest()==base,"marker insertion restored baseline");
            const auto rev=revision_;
            check(!insertMarkerAt("1a",0,rev)&&!insertMarkerAt(QString(65,u'1'),0,rev)&&!insertMarkerAt("1",0,rev-1)&&scriptDigest()==base,"invalid and stale insertion no source changes");
            const QString longId=QString(80,u'7');const QString longSource="#"+longId;
            MarkerListModel longModel(longSource,markers::Index::scan(longSource));
            check(longModel.rowCount()==1&&longModel.occurrence(longModel.index(0,0))->number==longId,"virtual list retains full long identifier despite compact label");
            const auto second=original.lastIndexOf("#12");bool listSeen=false,listClicked=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                auto *v=d?d->findChild<QListView*>("markerOccurrences"):nullptr;
                if(v&&d->objectName()=="markerListDialog"&&v->model()->rowCount()==3){
                    listSeen=v->model()->index(1,0).data(Qt::UserRole).toInt()==second;
                    const auto item=v->model()->index(1,0);v->scrollTo(item);
                    const auto pt=v->visualRect(item).center();const QPointF local(pt),global(v->viewport()->mapToGlobal(pt));
                    QMouseEvent press(QEvent::MouseButtonPress,local,local,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
                    QMouseEvent release(QEvent::MouseButtonRelease,local,local,global,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
                    QCoreApplication::sendEvent(v->viewport(),&press);QCoreApplication::sendEvent(v->viewport(),&release);
                    listClicked=d->result()==QDialog::Accepted;
                }
                if(d&&d->result()!=QDialog::Accepted)d->reject();
            });
            button("markerList")->click();
            check(listSeen&&listClicked&&editor_->textCursor().position()==second&&playback_.position()==snapshot_->markerPositionFor(second).value()&&playback_.mode()==Playback::Mode::Paused,"actual list click jumps to specific duplicate occurrence");
            check(markerNotice_->toolTip().contains(QStringLiteral("선택 위치"))&&scriptDigest()==base&&!jumpToMarker("12",rev,second+1),"list duplicate notice and invalid occurrence guard");
            check(!jumpToMarker("12",rev-1,second),"stale list generation cannot seek");
            const auto shared=snapshot_;const auto pos=playback_.position();const auto session=outputSession_;
            bool settingsSeen=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                auto *c=d?d->findChild<QCheckBox*>("showOutputMarkers"):nullptr;
                if(c){settingsSeen=!c->isChecked();c->setChecked(true);}
                if(d)d->reject();
            });
            showProductSettings();
            check(settingsSeen&&showOutputMarkers_&&snapshot_==shared&&revision_==rev&&playback_.position()==pos&&scriptDigest()==base&&!worker_.busy(),"actual visibility setting paint only");
            check(outputSession_==session,"visibility does not reopen output");
            QTemporaryDir prefs;check(prefs.isValid(),"isolated marker settings directory");
            const auto ini=prefs.filePath("marker.ini");
            {QSettings settings(ini,QSettings::IniFormat);check(!readMarkerVisibility(settings)&&writeMarkerVisibility(settings,true),"marker preference default hidden and explicit save");}
            {QSettings settings(ini,QSettings::IniFormat);check(readMarkerVisibility(settings),"marker preference restored");applyMarkerVisibility(readMarkerVisibility(settings));}
            stopOutput();check(startOutput()&&renderReady()&&showOutputMarkers_,"reopened output uses show preference");
            // A marker-only row isolates actual output pixels with lead off.
            txt::Script single;single.text=QStringLiteral("#999\nABC DEF\n마지막");
            check(replaceDraft(single,false,allow,why)&&waitLayout()&&renderReady(),"visibility pixel fixture after replacement");
            toggle("lead")->setChecked(false);toggle("enter")->setChecked(false);toggle("mirror")->setChecked(false);toggle("mirrorY")->setChecked(false);
            playback_.seek(0);refreshDisplay();const auto singleSnapshot=snapshot_;const auto singleDigest=scriptDigest();
            const auto bright=[&]{
                const auto image=output_->grabWindow().convertToFormat(QImage::Format_RGB32);
                const auto rect=outSurface_->canvasRect();if(image.isNull()||rect.isEmpty())return -1;
                const double sy=image.height()/outSurface_->height(),sx=image.width()/outSurface_->width(),scale=rect.height()/singleSnapshot->height;
                const int top=std::max(0,int(std::ceil((rect.top()+singleSnapshot->shiftAt(0)*scale)*sy)));
                const int bottom=std::min(image.height(),int(std::floor((rect.top()+(singleSnapshot->shiftAt(0)+singleSnapshot->rows.front().height)*scale)*sy)));
                const int left=std::max(0,int(std::ceil(rect.left()*sx))),right=std::min(image.width(),int(std::floor(rect.right()*sx)));
                int count=0;for(int y=top;y<bottom;++y){const auto *p=reinterpret_cast<const QRgb*>(image.constScanLine(y));for(int x=left;x<right;++x)if(std::max({qRed(p[x]),qGreen(p[x]),qBlue(p[x])})>100)++count;}return count;
            };
            check(until([&]{return outSurface_->renderedCues()>0&&bright()>0;}),"persisted shown marker actual output pixels");
            {QSettings settings(ini,QSettings::IniFormat);check(writeMarkerVisibility(settings,false),"persist hidden preference");}
            {QSettings settings(ini,QSettings::IniFormat);check(!readMarkerVisibility(settings),"hidden preference restored");applyMarkerVisibility(readMarkerVisibility(settings));settings.setValue("OutputMarkersV1/visibility","invalid");settings.sync();check(!readMarkerVisibility(settings),"invalid preference defaults hidden");}
            check(until([&]{return bright()==0;})&&snapshot_==singleSnapshot&&scriptDigest()==singleDigest,"hidden restored actual pixels without reflow or source change");
            stopOutput();log<<"MARKER_MANAGEMENT_PASS insertion=1 undo=1 occurrence=1 local_preference=1 pixels=1\n";log.flush();
        }

        // Active output contract: actual native windows, simulated metadata
        // changes and render-error signals; not a physical cable test.
        {
            txt::Script fixture;fixture.text=QStringLiteral("송출 안전 검사 ABC\n")+QString(500,u'가')+QStringLiteral("\n마지막");
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady()&&activeScreen_,"active screen contract established");
            const auto digest=scriptDigest();const auto rev=revision_;const auto target=activeScreen_->token;
            const auto preference=output::serialize(monitorChoice_);
            auto change=[&](output::ActiveChange expected,auto mutate){
                check(activeScreen_&&output_->isVisible(),"active contract before simulated change");
                auto it=std::find_if(screenInventory_.begin(),screenInventory_.end(),[&](const auto &screen){return screen.token==target;});
                if(it==screenInventory_.end())throw std::runtime_error("active test screen missing");
                mutate(*it);
                check(output::activeChange(*activeScreen_,screenInventory_)==expected,"simulated active change classification");
                const auto session=outputSession_,faults=outputFaultCount_;
                playback_.pause();playback_.seek(0);playback_.setSpeed(10);playback_.toggle();
                validateOutputTarget();
                check(!output_->isVisible()&&playback_.mode()==Playback::Mode::Paused&&outputFaultCount_==faults+1&&!activeScreen_&&!pendingGather_,"active change hides output pauses and clears restart intent");
                refreshScreenInventory();
                check(!output_->isVisible()&&outputSession_==session&&scriptDigest()==digest&&revision_==rev&&output::serialize(monitorChoice_)==preference,"topology reconciliation never restarts or modifies source/preference");
                check(startOutput()&&renderReady()&&activeScreen_&&outputSession_==session+1,"explicit restart obtains new screen contract");
            };
            change(output::ActiveChange::Geometry,[](auto &screen){screen.geometry.translate(17,0);});
            change(output::ActiveChange::Scale,[](auto &screen){screen.scale=screen.scale>0?screen.scale+0.5:1.0;});
            change(output::ActiveChange::Refresh,[](auto &screen){screen.refreshHz=screen.refreshHz>0?screen.refreshHz+10:60;});
            auto it=std::find_if(screenInventory_.begin(),screenInventory_.end(),[&](const auto &screen){return screen.token==target;});
            if(it==screenInventory_.end())throw std::runtime_error("work area test screen missing");
            it->availableGeometry.adjust(0,0,0,-1);const auto unchangedSession=outputSession_;
            validateOutputTarget();check(output_->isVisible()&&outputSession_==unchangedSession,"work area change preserves active session");
            refreshScreenInventory();
            // Explicit signal injection validates queued GUI safety handler
            // and session guard, without pretending to break a real GPU.
            const auto faults=outputFaultCount_;
            emit output_->sceneGraphError(QQuickWindow::ContextNotAvailable,QStringLiteral("simulated CI context error"));
            check(until([&]{return !output_->isVisible();})&&outputFaultCount_==faults+1&&playback_.mode()==Playback::Mode::Paused,"queued render error stops active output");
            check(startOutput()&&renderReady(),"explicit restart after simulated render error");
            emit output_->sceneGraphError(QQuickWindow::ContextNotAvailable,QStringLiteral("simulated stale CI context error"));
            stopOutput();check(startOutput()&&renderReady(),"new session after queued old render error");
            check(output_->isVisible()&&outputFaultCount_==faults+1&&revision_==rev&&scriptDigest()==digest,"stale renderer error cannot stop newer session");
            stopOutput();log<<"OUTPUT_ACTIVE_SAFETY_PASS simulated_topology=1 simulated_render_error=1 physical_hotplug=pending faults="<<outputFaultCount_<<"\n";log.flush();
        }

        // Native temporary power request on each actual output session,
        // synthetic power events test controller behavior, not physical sleep.
        {
            using E=output::PowerEvent;
            output::PowerState state;
            check(!state.blocked()&&state.observe(E::SystemSleep)&&state.blocked(),"power state sleep blocks");
            check(state.observe(E::SessionLock)&&state.observe(E::SystemWake)&&state.blocked(),"wake cannot clear lock");
            check(!state.observe(E::SessionUnlock)&&!state.blocked(),"unlock clears only lock");
            check(state.observe(E::SessionInactive)&&state.observe(E::DisplaySleep)&&state.blocked(),"independent session and display blocks");
            check(!state.observe(E::DisplayWake)&&state.blocked()&&!state.observe(E::SessionActive)&&!state.blocked(),"independent power reasons restored");
            check(!powerLease_.active(),"no idle request outside output");
            txt::Script fixture;fixture.text=QStringLiteral("전원 안전 검사 ABC\n")+QString(400,u'가')+QStringLiteral("\n마지막");
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&startOutput()&&renderReady()&&powerLease_.active()&&powerWatch_,"actual OS power request and event watch acquired");
            const auto digest=scriptDigest();const auto rev=revision_;
            const auto session=outputSession_;playback_.pause();
            check(powerLease_.active(),"paused output retains temporary request");
            check(startOutput()&&outputSession_==session&&powerLease_.active(),"duplicate start does not acquire another session");
            stopOutput();check(!output_->isVisible()&&!powerLease_.active(),"normal stop releases native power request");
            check(startOutput()&&renderReady()&&powerLease_.active(),"fresh output reacquires request");
            output_->hide();check(!powerLease_.active(),"native visibility loss releases request");
            check(startOutput()&&renderReady()&&powerLease_.active(),"explicit restart after native close");
            auto interrupt=[&](E event,E restore){
                playback_.pause();playback_.seek(0);playback_.setSpeed(10);playback_.toggle();
                const auto before=outputSession_,faults=outputFaultCount_;const auto pos=playback_.position();
                handlePowerEvent(event);
                check(!output_->isVisible()&&!powerLease_.active()&&playback_.mode()==Playback::Mode::Paused&&playback_.position()==pos&&outputFaultCount_==faults+1,"power event stops pauses and releases");
                check(!startOutput()&&outputSession_==before&&!powerLease_.active(),"known interrupted state rejects start");
                handlePowerEvent(restore);
                check(!output_->isVisible()&&outputSession_==before&&!powerLease_.active()&&scriptDigest()==digest&&revision_==rev,"wake unlock or restore never restarts");
                check(startOutput()&&renderReady()&&powerLease_.active(),"explicit restart after power state restored");
            };
            interrupt(E::SystemSleep,E::SystemWake);interrupt(E::SessionLock,E::SessionUnlock);
            interrupt(E::SessionInactive,E::SessionActive);interrupt(E::DisplaySleep,E::DisplayWake);
            handlePowerEvent(E::SystemWake);
            check(!output_->isVisible()&&!powerLease_.active(),"wake with missed sleep event still stops");
            check(startOutput()&&renderReady()&&powerLease_.active(),"explicit restart after wake");
            const auto faults=outputFaultCount_;
            emit output_->sceneGraphError(QQuickWindow::ContextNotAvailable,QStringLiteral("simulated CI power cleanup"));
            check(until([&]{return !output_->isVisible();})&&!powerLease_.active()&&outputFaultCount_==faults+1,"renderer error releases native power request");
            check(scriptDigest()==digest&&revision_==rev,"power lifecycle preserves document");
            log<<"OUTPUT_POWER_PASS native_request=1 native_watch=1 release=1 simulated_events=1 physical_sleep_lock=pending\n";log.flush();
        }

        // 06-04C: no screenshot forces a render during callback measurement.
        {
            setWorkspaceMode(0);playback_.pause();
            check(startOutput()&&until([&]{return meterExposed(previewWindow_)&&meterExposed(output_.get());}),"timing fixture both windows exposed");
            editor_->setPlainText(QStringLiteral("프레임 진단 timing fixture\nsecond line\nthird line"));
            const auto measured=revision_;
            check(waitLayout()&&until([&]{
                return previewMeter_->timing(measured).callback>=0&&outputMeter_->timing(measured).callback>=0;
            }),"both actual callbacks observed for current layout revision");
            const auto p=previewMeter_->timing(measured),o=outputMeter_->timing(measured);
            check(firstViewportMs_>=0&&p.request==firstViewportMs_&&o.request==firstViewportMs_&&
                  p.scene>=p.request&&p.callback>=p.scene&&o.scene>=o.request&&o.callback>=o.scene,
                  "separate scene and callback times ordered after common request");
            log<<"OUTPUT_FRAME_TIMING preview_request_ms="<<p.request<<" preview_scene_ms="<<p.scene<<" preview_callback_ms="<<p.callback
               <<" output_request_ms="<<o.request<<" output_scene_ms="<<o.scene<<" output_callback_ms="<<o.callback<<" full_ms="<<changeMs_<<"\n";
            editor_->setPlainText(QStringLiteral("superseded frame timing"));
            editor_->setPlainText(QStringLiteral("latest frame timing\nsecond line"));
            const auto latest=revision_;
            check(latest>measured&&waitLayout()&&until([&]{return previewMeter_->timing(latest).callback>=0&&outputMeter_->timing(latest).callback>=0;}),
                  "rapid edit latest revision receives both callbacks");
            check(previewMeter_->timing(measured).callback<0&&outputMeter_->timing(measured).callback<0,"superseded revision timing unavailable");
            stopOutput();
            check(until([&]{return !output_->isVisible();}),"timing fixture output closed");
            check(startOutput()&&until([&]{return meterExposed(output_.get());})&&renderReady(),"timing fixture reopened output rendered");
            check(outputMeter_->timing(latest).callback<0,"reopened output cannot complete previous revision timing");
            setWorkspaceMode(1);
            check(until([&]{return !meterExposed(previewWindow_);}),"timing fixture preview not exposed");
            editor_->setPlainText(QStringLiteral("hidden preview timing\nsecond line"));
            const auto hidden=revision_;
            check(waitLayout()&&until([&]{return outputMeter_->timing(hidden).callback>=0;})&&previewMeter_->timing(hidden).callback<0,
                  "hidden preview does not block or contaminate output timing");
            setWorkspaceMode(0);
            check(until([&]{return meterExposed(previewWindow_);})&&previewMeter_->timing(hidden).callback<0,"later preview exposure does not backfill timing");
            stopOutput();check(until([&]{return !output_->isVisible();}),"timing fixture stopped cleanly");
            log<<"OUTPUT_FRAME_TIMING_PASS scene=1 callback=1 session=1 hidden=1 physical_scanout=pending\n";log.flush();
        }

        // High-density real output texture path, independent of panel resolution.
        {
            setWorkspaceMode(0);playback_.pause();
            editor_->setPlainText(QStringLiteral("선명한 송출 ABC #42\n두 번째 줄\n마지막"));
            check(waitLayout()&&startOutput()&&renderReady(),"sharp output fixture ready");
            const auto snap=displaySnapshot_;const auto rev=revision_;const auto digest=scriptDigest();const auto pos=playback_.position();
            // Force a larger logical surface, without changing desktop mode.
            outSurface_->setSize(QSizeF(snap->width*2,snap->height*2));
            check(until([&]{return outSurface_->sharpScale()>=2&&outSurface_->sharpRows()>0;}),"actual output scene uploads high density textures");
            check(displaySnapshot_==snap&&revision_==rev&&scriptDigest()==digest&&playback_.position()==pos&&preview_->sharpScale()==1,
                "sharp output preserves shared geometry position and normal preview");
            const auto used=sharpCache_;check(used&&used->bytes<=32ll*1024*1024,"sharp viewport bounded CPU cache");
            outSurface_->setSize(QSizeF(snap->width/4.0,snap->height/4.0));
            check(until([&]{return outSurface_->sharpScale()==1&&outSurface_->sharpRows()==0;}),"return to small output drops high density textures");
            stopOutput();
            log<<"OUTPUT_SHARP_PASS viewport=1 geometry=1 budget=1 physical_quality=pending\n";log.flush();
        }

        // Complete operator table, persistence and real event dispatch.
        {
            OperatorKeys defaults;LineKeys defaultLines;
            check(operatorKeyError(defaults,defaultLines).isEmpty(),"operator defaults valid");
            auto custom=defaults;auto lines=defaultLines;
            custom.keys[size_t(OperatorAction::Reverse)]=QKeySequence(Qt::ALT|Qt::Key_Left);
            custom.keys[size_t(OperatorAction::Play)]=QKeySequence(Qt::Key_F8);
            custom.keys[size_t(OperatorAction::Output)]=QKeySequence(Qt::Key_F9);
            custom.keys[size_t(OperatorAction::Fullscreen)]=QKeySequence(Qt::Key_F10);
            check(operatorKeyError(custom,lines).isEmpty(),"custom operator table valid");
            auto legacy=encodeOperatorKeys(custom,lines).mid(0,14);legacy.removeAt(7);OperatorKeys migrated;LineKeys migratedLines;
            check(decodeOperatorKeys(legacy,migrated,migratedLines)&&migrated.keys[7]==QKeySequence(Qt::Key_F6),"legacy operator table preserves keys and gains pin shortcut");
            legacy[0]="F6";check(decodeOperatorKeys(legacy,migrated,migratedLines)&&migrated.keys[0]==QKeySequence(Qt::Key_F6)&&migrated.keys[7].isEmpty(),"legacy F6 collision preserves old key and disables new binding");
            auto legacy14=encodeOperatorKeys(custom,lines).mid(0,14);
            legacy14[0]="Shift+Left";
            check(decodeOperatorKeys(legacy14,migrated,migratedLines)&&migrated.keys[0]==QKeySequence(Qt::SHIFT|Qt::Key_Left)&&
                migrated.keys[size_t(OperatorAction::Slower2)].isEmpty()&&migrated.keys[size_t(OperatorAction::Faster2)]==defaults.keys[size_t(OperatorAction::Faster2)]&&
                migrated.speedSteps==defaults.speedSteps,"legacy custom shortcut wins over new second-step default");
            custom.speedSteps={3,7};
            custom.keys[size_t(OperatorAction::Slower2)]=QKeySequence(Qt::SHIFT|Qt::Key_F12);
            custom.keys[size_t(OperatorAction::Faster2)]=QKeySequence(Qt::Key_F13);
            check(allKeyError(custom,lines,editKeys_).isEmpty(),"custom two-step operator table valid with current editing shortcuts");
            auto bad=custom;bad.keys[0]=bad.keys[1];check(!operatorKeyError(bad,lines).isEmpty(),"duplicate operator keys rejected");
            auto conflict=lines;conflict.keys[0]=custom.keys[0];check(!operatorKeyError(custom,conflict).isEmpty(),"operator and line collision rejected");
            for(int code:{Qt::Key_1,Qt::Key_Enter,Qt::Key_Escape,Qt::Key_Tab}){
                bad=custom;bad.keys[0]=QKeySequence(code);check(!operatorKeyError(bad,lines).isEmpty(),"marker and focus reservations enforced");
            }
            bad=custom;bad.keys[0]=QKeySequence(QKeySequence::Save);check(!operatorKeyError(bad,lines).isEmpty(),"file shortcut collision rejected");
            QTemporaryDir settingsDir;check(settingsDir.isValid(),"isolated operator settings directory");
            const auto path=settingsDir.filePath("keys.ini");
            {QSettings cfg(path,QSettings::IniFormat);check(writeOperatorKeys(cfg,custom,lines),"operator settings persist");}
            OperatorKeys loaded;LineKeys loadedLines;
            {QSettings cfg(path,QSettings::IniFormat);check(decodeOperatorKeys(cfg.value("OperatorKeysV1/table").toStringList(),loaded,loadedLines)&&encodeOperatorKeys(loaded,loadedLines)==encodeOperatorKeys(custom,lines),"operator settings roundtrip");}
            auto malformed=encodeOperatorKeys(custom,lines);malformed[0]="";check(!decodeOperatorKeys(malformed,loaded,loadedLines)&&encodeOperatorKeys(loaded,loadedLines)==encodeOperatorKeys(custom,lines),"malformed operator table does not mutate current keys");
            malformed=encodeOperatorKeys(custom,lines);malformed[17]="0";
            check(!decodeOperatorKeys(malformed,loaded,loadedLines)&&encodeOperatorKeys(loaded,loadedLines)==encodeOperatorKeys(custom,lines),"invalid saved speed increment rejected atomically");
            bool operatorDialogSaved=false,inlineConflict=false,inlineNavigation=false,inlineDiscard=false;
            const auto beforeOps=encodeOperatorKeys(operatorKeys_,lineKeys_),beforeEdit=encodeEditKeys(editKeys_);
            {QSettings cfg(path,QSettings::IniFormat);cfg.setValue("OutputMarkersV1/visibility","show");cfg.sync();
             check(writePresetPreferences(cfg,custom,lines,editKeys_)&&cfg.value("OutputMarkersV1/visibility").toString()=="show"&&
                cfg.value("OperatorKeysV1/table").toStringList()==encodeOperatorKeys(custom,lines)&&cfg.value("EditKeysV1/table").toStringList()==beforeEdit,
                "combined shortcut persistence leaves marker preference untouched");
             auto invalid=editKeys_;invalid.keys[0]=custom.keys[0];
             check(!writePresetPreferences(cfg,custom,lines,invalid)&&cfg.value("EditKeysV1/table").toStringList()==beforeEdit,
                "combined invalid shortcut persistence leaves both tables unchanged");}

            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                for(size_t i=0;i<custom.keys.size();++i){
                    auto *e=d->findChild<QKeySequenceEdit*>(QStringLiteral("operatorKey%1").arg(int(i)));if(!e){d->reject();return;}e->setKeySequence(custom.keys[i]);
                }
                for(size_t i=0;i<custom.speedSteps.size();++i){
                    auto *step=d->findChild<QSpinBox*>(QStringLiteral("speedStep%1").arg(int(i+1)));if(!step){d->reject();return;}step->setValue(custom.speedSteps[i]);
                }
                auto *apply=d->findChild<QPushButton*>("applyInlineKeys");
                auto *nav=d->findChild<QListWidget*>("settingsNavigation");
                auto *edit=d->findChild<QKeySequenceEdit*>("editKey0");
                auto *preset=d->findChild<QWidget*>("presetPanel");
                auto *step=d->findChild<QSpinBox*>("speedStep1");
                auto *status=d->findChild<QLabel*>("inlineKeyStatus");
                if(!apply||!nav||!edit||!preset||!step||!status){d->reject();return;}
                const auto oldEdit=edit->keySequence();
                edit->setKeySequence(custom.keys[0]);apply->click();
                inlineConflict=QApplication::activeModalWidget()==d&&status->text().contains(QStringLiteral("적용하지 않았습니다"))&&
                    encodeOperatorKeys(operatorKeys_,lineKeys_)==beforeOps&&encodeEditKeys(editKeys_)==beforeEdit;
                edit->setKeySequence(oldEdit);
                nav->setCurrentRow(2);const bool presetVisible=preset->isVisible()&&!apply->isVisible();
                nav->setCurrentRow(4);const bool diagVisible=diagnostics_->isVisible()&&d->isAncestorOf(diagnostics_);
                nav->setCurrentRow(1);
                inlineNavigation=presetVisible&&diagVisible&&apply->isVisible()&&edit->isVisible()&&step->value()==custom.speedSteps[0]&&QApplication::activeModalWidget()==d;
                apply->click();operatorDialogSaved=d->isVisible()&&status->text().contains(QStringLiteral("적용 완료"));
                step->setValue(99);d->reject();
            });
            showProductSettings(1);
            check(operatorDialogSaved&&encodeOperatorKeys(operatorKeys_,lineKeys_)==encodeOperatorKeys(custom,lines),"actual inline operator settings saves step amounts and keys");
            check(inlineConflict&&inlineNavigation,"one settings window exposes both key tables, presets and diagnostics; draft conflict is atomic");
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());auto *step=d?d->findChild<QSpinBox*>("speedStep1"):nullptr;
                inlineDiscard=step&&step->value()==custom.speedSteps[0]&&!diagnostics_->isVisible();
                if(d)d->reject();
            });
            showProductSettings(1);
            check(inlineDiscard,"unapplied shortcut changes discarded on close and reopened values match applied state");
            check(keyHint_->text().contains(custom.label(OperatorAction::Play))&&keyHint_->text().contains(custom.label(OperatorAction::Output)),"live diagnostic shortcut labels");
            setWorkspaceMode(0);editor_->setPlainText(QStringLiteral("첫 줄\n둘째 줄\n셋째 줄\n넷째 줄"));
            check(waitLayout(),"custom shortcut fixture ready");
            editor_->clearFocus();editorView_->clearFocus();setFocus();if(auto *f=QApplication::focusWidget())f->clearFocus();
            playback_.pause();playback_.setSpeed(10);playback_.seek(100);
            key(QEvent::KeyPress,Qt::Key_Space);check(playback_.mode()==Playback::Mode::Paused,"old play key disabled after remap");
            key(QEvent::KeyPress,Qt::Key_F8);check(playback_.mode()==Playback::Mode::Forward,"new play key executes");
            key(QEvent::KeyPress,Qt::Key_F8);check(playback_.mode()==Playback::Mode::Paused,"new play key pauses");
            key(QEvent::KeyPress,Qt::Key_Right);check(playback_.speed()==13&&playback_.mode()==Playback::Mode::Paused,"custom first acceleration amount");
            key(QEvent::KeyPress,Qt::Key_F13);check(playback_.speed()==20,"custom second acceleration amount");
            key(QEvent::KeyPress,Qt::Key_F12,Qt::ShiftModifier);check(playback_.speed()==13,"custom second deceleration amount");
            key(QEvent::KeyPress,Qt::Key_Left);check(playback_.speed()==10,"custom first deceleration amount");
            button("transportFaster")->click();button("transportSlower")->click();check(playback_.speed()==10&&speed_->singleStep()==3,"transport buttons and spin step obey first amount");
            key(QEvent::KeyPress,Qt::Key_F8);playback_.setSpeed(3);
            key(QEvent::KeyPress,Qt::Key_Left);check(playback_.speed()==0&&playback_.mode()==Playback::Mode::Forward,"operator deceleration holds active zero");
            const auto round=playback_.readingRound();
            key(QEvent::KeyPress,Qt::Key_F13);check(playback_.speed()==7&&playback_.mode()==Playback::Mode::Forward&&playback_.readingRound()==round,"second acceleration resumes same round");
            playback_.pause();playback_.setSpeed(0);playback_.seek(100);
            key(QEvent::KeyPress,Qt::Key_Left,reverseModifier());check(playback_.speed()==0&&playback_.mode()==Playback::Mode::Paused,"old protected reverse key disabled");
            key(QEvent::KeyPress,Qt::Key_Left,Qt::AltModifier);check(playback_.speed()==-3&&playback_.mode()==Playback::Mode::Reverse,"new protected reverse key executes signed reversal with first amount");
            key(QEvent::KeyPress,Qt::Key_Backspace);check(playback_.position()==0&&playback_.mode()==Playback::Mode::Paused,"reset safety retained");
            key(QEvent::KeyPress,Qt::Key_F5);check(!output_||!output_->isVisible(),"old output key disabled");
            key(QEvent::KeyPress,Qt::Key_F9);check(until([&]{return output_&&output_->isVisible()&&output_->isExposed();}),"custom output key opens native window");
            playback_.pause();playback_.setSpeed(10);editor_->clearFocus();editorView_->clearFocus();if(auto *f=QApplication::focusWidget())f->clearFocus();
            QKeyEvent outputAccel(QEvent::KeyPress,Qt::Key_F13,Qt::NoModifier);QCoreApplication::sendEvent(output_.get(),&outputAccel);
            check(playback_.speed()==17&&playback_.mode()==Playback::Mode::Paused,"second speed step works on actual output event without autoplay");
            QKeyEvent emergency(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);QCoreApplication::sendEvent(output_.get(),&emergency);
            check(until([&]{return !output_->isVisible();}),"fixed Escape emergency closes remapped output");
            operatorKeys_=defaults;lineKeys_=defaultLines;updateKeyHint();
            check(encodeOperatorKeys(operatorKeys_,lineKeys_)==encodeOperatorKeys(OperatorKeys{},LineKeys{}),"operator default restoration");
            log<<"OPERATOR_KEYS_PASS dispatch=1 persistence=1 collision=1 emergency=1 physical_os=pending\n";log.flush();
            log<<"SPEED_STEPS_PASS increments=1 persistence=1 old_table=1 output_scope=1 active_zero=1\n";log.flush();
        }
        {
            EditKeys defaults;OperatorKeys ops;LineKeys lines;
            check(allKeyError(ops,lines,defaults).isEmpty(),"platform file and edit defaults valid");
            auto custom=defaults;
            custom.keys[size_t(EditAction::Save)]=QKeySequence(Qt::Key_F2);
            custom.keys[size_t(EditAction::Find)]=QKeySequence(Qt::Key_F3);
            custom.keys[size_t(EditAction::Undo)]=QKeySequence(Qt::Key_F6);
            custom.keys[size_t(EditAction::Redo)]=QKeySequence(Qt::Key_F7);
            custom.keys[size_t(EditAction::Paste)]=QKeySequence(Qt::Key_F8);
            // F6 was a valid custom Undo before the pin action existed.
            // Exercise the same migration path used by startup and presets.
            check(!allKeyError(ops,lines,custom).isEmpty(),"new pin default conflicts with existing F6 undo");
            EditKeys migratedEdit;auto explicitOps=ops;
            const auto oldEditValues=encodeEditKeys(custom);
            check(!decodeEditKeysWithPinMigration(oldEditValues,explicitOps,lines,migratedEdit,false)&&encodeOperatorKeys(explicitOps,lines)==encodeOperatorKeys(ops,lines),"explicit new operator table rejects F6 edit conflict");
            check(decodeEditKeysWithPinMigration(oldEditValues,ops,lines,migratedEdit,true)&&ops.keys[size_t(OperatorAction::Topmost)].isEmpty()&&encodeEditKeys(migratedEdit)==oldEditValues,"legacy edit migration preserves F6 undo and unassigns only new pin");
            OperatorKeys migratedOps;LineKeys migratedLines;
            check(decodeOperatorKeys(encodeOperatorKeys(ops,lines),migratedOps,migratedLines)&&encodeOperatorKeys(migratedOps,migratedLines)==encodeOperatorKeys(ops,lines),"unassigned pin persists and roundtrips");
            auto malformedOld=oldEditValues;malformedOld[0]="";
            auto beforeOps=ops;const auto beforeEdit=encodeEditKeys(migratedEdit);
            check(!decodeEditKeysWithPinMigration(malformedOld,ops,lines,migratedEdit,true)&&encodeOperatorKeys(ops,lines)==encodeOperatorKeys(beforeOps,lines)&&encodeEditKeys(migratedEdit)==beforeEdit,"invalid legacy edit table leaves both bindings unchanged");
            check(allKeyError(ops,lines,custom).isEmpty(),"custom file edit table valid");
            auto oldFormat=encodeEditKeys(custom).mid(0,int(firstFormatAction));oldFormat[int(EditAction::Save)]="Ctrl+B";
            EditKeys oldFormatMigrated;
            check(decodeEditKeys(oldFormat,ops,lines,oldFormatMigrated)&&oldFormatMigrated.keys[size_t(EditAction::Save)]==defaultEditKey(size_t(EditAction::Bold))&&
                oldFormatMigrated.keys[size_t(EditAction::Bold)].isEmpty()&&oldFormatMigrated.keys[size_t(EditAction::Italic)]==defaults.keys[size_t(EditAction::Italic)],
                "legacy file binding wins over new formatting shortcut");
            auto oldOpFormat=ops;oldOpFormat.keys[size_t(OperatorAction::Play)]=defaultEditKey(size_t(EditAction::Italic));
            check(decodeEditKeys(encodeEditKeys(custom).mid(0,int(firstFormatAction)),oldOpFormat,lines,oldFormatMigrated)&&
                oldFormatMigrated.keys[size_t(EditAction::Italic)].isEmpty(),"legacy operator binding wins over new formatting shortcut");
            const auto emptyFormat=encodeEditKeys(oldFormatMigrated);
            check(decodeEditKeys(emptyFormat,oldOpFormat,lines,oldFormatMigrated)&&encodeEditKeys(oldFormatMigrated)==emptyFormat,"explicit unassigned formatting shortcut roundtrips");
            custom.keys[size_t(EditAction::Bold)]=QKeySequence(Qt::CTRL|Qt::SHIFT|Qt::Key_B);
            custom.keys[size_t(EditAction::Italic)]=QKeySequence(Qt::CTRL|Qt::SHIFT|Qt::Key_I);
            auto bad=custom;bad.keys[0]=QKeySequence(Qt::Key_A);check(!allKeyError(ops,lines,bad).isEmpty(),"plain typing cannot be a file shortcut");
            bad=custom;bad.keys[0]=QKeySequence(Qt::SHIFT|Qt::Key_A);check(!allKeyError(ops,lines,bad).isEmpty(),"shift printable cannot be a file shortcut");
            bad=custom;bad.keys[0]=QKeySequence(Qt::Key_F5);check(!allKeyError(ops,lines,bad).isEmpty(),"file operator collision rejected");
            bad=custom;bad.keys[0]=custom.keys[1];check(!allKeyError(ops,lines,bad).isEmpty(),"file duplicate rejected");
            bad=custom;bad.keys[0]=QKeySequence(QKeySequence::Copy);check(!allKeyError(ops,lines,bad).isEmpty(),"standard editor alias reserved");
            auto badOps=ops;badOps.keys[0]=custom.keys[size_t(EditAction::Save)];
            check(!allKeyError(badOps,lines,custom).isEmpty(),"operator cannot steal custom file key");
            QTemporaryDir temp;check(temp.isValid(),"isolated edit settings directory");
            const auto ini=temp.filePath("edit.ini");
            {QSettings cfg(ini,QSettings::IniFormat);check(writeEditKeys(cfg,ops,lines,custom),"persist file edit table");}
            EditKeys loaded;
            {QSettings cfg(ini,QSettings::IniFormat);check(decodeEditKeys(cfg.value("EditKeysV1/table").toStringList(),ops,lines,loaded)&&encodeEditKeys(loaded)==encodeEditKeys(custom),"file edit table roundtrip");}
            auto malformed=encodeEditKeys(custom);malformed[0]="";
            check(!decodeEditKeys(malformed,ops,lines,loaded)&&encodeEditKeys(loaded)==encodeEditKeys(custom),"invalid edit table preserves current");
            operatorKeys_=ops;lineKeys_=lines;updateKeyHint();
            bool editDialogSaved=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                for(size_t i=0;i<custom.keys.size();++i){
                    auto *e=d->findChild<QKeySequenceEdit*>(QStringLiteral("editKey%1").arg(int(i)));if(!e){d->reject();return;}e->setKeySequence(custom.keys[i]);
                }
                if(auto *apply=d->findChild<QPushButton*>("applyInlineKeys")){editDialogSaved=apply->isVisible();apply->click();if(d->isVisible())d->reject();}
                else d->reject();
            });
            showProductSettings(1);check(editDialogSaved&&encodeEditKeys(editKeys_)==encodeEditKeys(custom),"actual file/edit dialog saves formatting shortcut remaps");
            check(findChild<QAction*>("fileSave")->shortcut()==custom.keys[size_t(EditAction::Save)]&&findKey_->key()==custom.keys[size_t(EditAction::Find)],"actual menu and find shortcut bindings updated");
            setWorkspaceMode(0);findPanel_->hide();editor_->setPlainText(QStringLiteral("ABC"));
            editor_->moveCursor(QTextCursor::End);editor_->insertPlainText(QStringLiteral("DEF"));
            const auto send=[&](QObject *target,const QKeySequence &seq){
                QKeyEvent e(QEvent::KeyPress,seq[0].key(),seq[0].keyboardModifiers());QCoreApplication::sendEvent(target,&e);
            };
            send(editor_,defaults.keys[size_t(EditAction::Undo)]);
            check(editor_->toPlainText()==QStringLiteral("ABCDEF"),"old native undo key suppressed after remap");
            send(editor_,custom.keys[size_t(EditAction::Undo)]);
            check(editor_->toPlainText()==QStringLiteral("ABC"),"custom undo actual editor event");
            send(editor_,custom.keys[size_t(EditAction::Redo)]);
            check(editor_->toPlainText()==QStringLiteral("ABCDEF"),"custom redo actual editor event");
            QApplication::clipboard()->setText(QStringLiteral(" PASTE"));
            editor_->moveCursor(QTextCursor::End);send(editor_,custom.keys[size_t(EditAction::Paste)]);
            check(editor_->toPlainText()==QStringLiteral("ABCDEF PASTE"),"custom plain paste uses safe existing path");
            const auto unchanged=editor_->toPlainText();
            findQuery_->setText(QStringLiteral("find input"));send(findQuery_,custom.keys[size_t(EditAction::Undo)]);
            check(editor_->toPlainText()==unchanged,"custom edit key does not modify script from find input");
            QKeyEvent ordinary(QEvent::KeyPress,Qt::Key_A,Qt::NoModifier,QStringLiteral("a"));
            QCoreApplication::sendEvent(editor_,&ordinary);
            check(editor_->toPlainText().endsWith(QStringLiteral("a")),"ordinary character input preserved");
            editor_->setPlainText(QStringLiteral("ABCD"));
            QTextCharFormat normal;normal.setFontWeight(QFont::Normal);normal.setFontItalic(false);normal.setFontUnderline(false);normal.setFontStrikeOut(false);
            applyCharacter(*editor_->document(),QTextCursor(editor_->document()),normal);select(0,2);
            send(editor_,defaults.keys[size_t(EditAction::Bold)]);send(editor_,defaults.keys[size_t(EditAction::Italic)]);
            check(fmtAt(0).fontWeight()<QFont::Bold&&!fmtAt(0).fontItalic()&&editor_->toPlainText()=="ABCD","remapped format defaults do not modify script");
            send(editor_,custom.keys[size_t(EditAction::Bold)]);send(editor_,custom.keys[size_t(EditAction::Italic)]);
            send(editor_,custom.keys[size_t(EditAction::Underline)]);send(editor_,custom.keys[size_t(EditAction::Strike)]);
            select(0,2);
            check(fmtAt(0).fontWeight()>=QFont::Bold&&fmtAt(0).fontItalic()&&fmtAt(0).fontUnderline()&&fmtAt(0).fontStrikeOut()&&
                fmtAt(3).fontWeight()<QFont::Bold&&!fmtAt(3).fontItalic()&&!fmtAt(3).fontUnderline()&&!fmtAt(3).fontStrikeOut(),"format shortcuts apply all four attributes only to selection");
            check(button("bold")->isChecked()&&button("italic")->isChecked()&&button("underline")->isChecked()&&button("strike")->isChecked()&&
                button("bold")->toolTip().contains(custom.label(EditAction::Bold)),"format shortcuts reflect toolbar state and custom hint");
            send(findQuery_,custom.keys[size_t(EditAction::Bold)]);check(fmtAt(0).fontWeight()>=QFont::Bold,"format shortcut excluded from find field");
            send(editor_,custom.keys[size_t(EditAction::Bold)]);check(fmtAt(0).fontWeight()<QFont::Bold&&fmtAt(0).fontItalic(),"format shortcut toggles only requested property");
            select(3,3);send(editor_,custom.keys[size_t(EditAction::Bold)]);
            check(fmtAt(0).fontWeight()>=QFont::Bold&&fmtAt(3).fontWeight()>=QFont::Bold,"format shortcut uses whole script without selection");
            log<<"FORMAT_KEYS_PASS custom=1 migration=1 selection=1 whole=1 scope=1 toolbar=1\n";log.flush();
            editKeys_=defaults;operatorKeys_=OperatorKeys{};updateKeyHint();updateEditKeys();
            check(findChild<QAction*>("fileSave")->shortcut()==defaults.keys[size_t(EditAction::Save)]&&findKey_->key()==defaults.keys[size_t(EditAction::Find)],"file and find defaults restored");
            select(0,2);send(editor_,defaults.keys[size_t(EditAction::Bold)]);send(editor_,defaults.keys[size_t(EditAction::Italic)]);
            check(fmtAt(0).fontWeight()<QFont::Bold&&!fmtAt(0).fontItalic()&&fmtAt(3).fontWeight()>=QFont::Bold,"restored default format shortcuts toggle current selection");
            editor_->setPlainText(QStringLiteral("default undo baseline"));
            editor_->moveCursor(QTextCursor::End);editor_->insertPlainText(QStringLiteral(" changed"));
            send(editor_,defaults.keys[size_t(EditAction::Undo)]);
            check(editor_->toPlainText()==QStringLiteral("default undo baseline"),"native default editor undo restored");
            check(waitLayout(),"remapped editing changes publish normally");
            log<<"FILE_EDIT_KEYS_PASS persistence=1 collision=1 editor_dispatch=1 menu_binding=1 physical_os=pending\n";log.flush();
        }
        {
            QTemporaryDir box;check(box.isValid(),"isolated preset UI directory");
            // Earlier compatibility/performance sections deliberately restore Classic.
            // Construct the production Geometry document explicitly, just as the
            // real file controller does; do not bypass the preset schema guard.
            check(!recovery_&&!recoveryJob_.valid(),"preset fixture has no prior recovery writer");
            stopOutputImmediately();playback_.pause();playback_.stopReverse();
            storageSchema_=txt::OutputSchema::Geometry;
            txt::Script fixture;fixture.settings=txt::defaultSettings(storageSchema_);
            fixture.text=QStringLiteral("프리셋 테스트\nABC");
            output::Geometry geometry;geometry.canvasHeight=720;geometry.marginLeft=1000;geometry.leadOpacity=64;
            fixture.settings->insert("output",geometry.json());
            fixture.characterRuns={{0,3,QJsonObject{{"foreground","#FFFF3333"}}}};
            QString fixtureWhy;
            check(replaceDraft(fixture,false,allow,fixtureWhy)&&waitLayout(),"preset fixture published");
            check(storageSchema_==txt::OutputSchema::Geometry&&outputGeometry_&&outputGeometry_->json()==geometry.json(),"preset UI uses geometry schema");
            // Verify preservation on a genuinely bound, dirty file with undo,
            // rather than an unbound draft with an empty history.
            const auto sourcePath=box.filePath("source.txt");
            check(persistObserved(txt::readFile(sourcePath).stamp,false,fixtureWhy)&&activeFile_.has_value()&&!dirtyCurrent(),"preset fixture saved and bound");
            const auto savedSource=txt::readFile(sourcePath);
            editor_->moveCursor(QTextCursor::End);editor_->insertPlainText(QStringLiteral(" changed"));
            check(waitLayout()&&dirtyCurrent()&&editor_->document()->isUndoAvailable(),"preset fixture has unsaved edit and native undo");
            presetPathOverride_=box.filePath("catalog.json");
            playback_.pause();playback_.stopReverse();playback_.setSpeed(23);refreshControls();
            QTextCursor sel(editor_->document());sel.setPosition(0);sel.setPosition(3,QTextCursor::KeepAnchor);
            {QScopedValueRollback<bool> guard(syncing_,true);editor_->setTextCursor(sel);}
            pendingFollow_=-1;playback_.seek(std::min(100.0,playback_.end()));refreshDisplay();
            const auto beforeText=editor_->toPlainText();const auto beforeFile=activeFile_;const auto beforeDigest=cleanDigest_;
            const auto beforeRevision=recoveryRevision_;const auto beforeModified=editor_->document()->isModified();
            const auto beforePosition=playback_.position();const auto beforeUndo=editor_->document()->isUndoAvailable();
            preset::Value captured;QString why;
            const bool capturedOk=capturePreset(captured,why);
            if(!capturedOk){log<<"PRESET_CAPTURE_DIAGNOSTIC "<<why<<"\n";log.flush();}
            check(capturedOk&&captured.environment.speed==23&&captured.settings==currentBaseline().settings,"live preset captures global settings not cursor");
            check(captured.settings.value("output").toObject()==geometry.json()&&
                captured.settings.value("defaultStyle").toObject().value("foreground").toString()!="#FFFF3333"&&
                fmtAt(0).foreground().color()==QColor("#FF3333"),"preset captures geometry and global color rather than selected local red");
            check(captured.localShortcuts.value("platform").toString()==presetPlatform()&&
                captured.localShortcuts.value("operator").toArray()==QJsonArray::fromStringList(encodeOperatorKeys(operatorKeys_,lineKeys_))&&
                captured.localShortcuts.value("edit").toArray()==QJsonArray::fromStringList(encodeEditKeys(editKeys_)),"live preset captures both local shortcut tables");
            bool seen=false,created=false,defaulted=false,renamed=false,duplicated=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *list=d->findChild<QComboBox*>("presetList");auto *save=d->findChild<QPushButton*>("presetSave");
                auto *def=d->findChild<QPushButton*>("presetDefault");auto *rename=d->findChild<QPushButton*>("presetRename");
                auto *copy=d->findChild<QPushButton*>("presetDuplicate");
                seen=list&&save&&def&&rename&&copy;if(!seen){d->reject();return;}
                const auto enterName=[&](QPushButton *button,const QString &value){
                    QTimer::singleShot(0,d,[value]{
                        if(auto *input=qobject_cast<QInputDialog*>(QApplication::activeModalWidget())){input->setTextValue(value);input->accept();}
                    });
                    button->click();
                };
                enterName(save,QStringLiteral("방송용"));
                auto state=preset::readCatalog(presetPathOverride_);
                created=state.ok()&&state.catalog.entries.size()==1&&state.catalog.entries[0].value.json()==captured.json();
                if(created){def->click();state=preset::readCatalog(presetPathOverride_);defaulted=state.catalog.defaultName==QStringLiteral("방송용");
                    enterName(rename,QStringLiteral("방송 2"));state=preset::readCatalog(presetPathOverride_);renamed=state.catalog.defaultName==QStringLiteral("방송 2");
                    enterName(copy,QStringLiteral("복제"));state=preset::readCatalog(presetPathOverride_);duplicated=state.catalog.entries.size()==2&&state.catalog.entries[1].value.json()==captured.json();}
                d->reject();
            });
            showProductSettings(2);
            check(seen&&created&&defaulted&&renamed&&duplicated,"actual preset manager saves renames duplicates and assigns default");
            check(editor_->toPlainText()==beforeText&&editor_->textCursor().anchor()==sel.anchor()&&editor_->textCursor().position()==sel.position()&&
                cleanDigest_==beforeDigest&&recoveryRevision_==beforeRevision&&editor_->document()->isModified()==beforeModified&&
                editor_->document()->isUndoAvailable()==beforeUndo&&playback_.mode()==Playback::Mode::Paused&&playback_.position()==beforePosition&&
                activeFile_.has_value()==beforeFile.has_value()&&(!beforeFile||txt::sameStamp(*activeFile_,*beforeFile)),"preset management preserves live document history file and playback");
            const auto catalog=preset::readCatalog(presetPathOverride_);
            check(catalog.ok()&&catalog.catalog.defaultName==QStringLiteral("방송 2"),"catalog persisted across dialog close");
            check(savedSource.ok()&&txt::sameStamp(savedSource.stamp,txt::readFile(sourcePath).stamp)&&
                txt::readFile(sourcePath).bytes==savedSource.bytes&&dirtyCurrent(),"preset management preserves saved source bytes and unsaved changes");
            log<<"PRESET_MANAGER_PASS capture=1 local_keys=1 dialog=1 persistence=1 live_preservation=1\n";log.flush();
            presetSettingsOverride_=box.filePath("local.ini");
            auto target=captured;
            auto style=target.settings.value("defaultStyle").toObject();style.insert("foreground","#FF1122CC");style.insert("fontSize",38);style.insert("sizeUnit","px");
            target.settings.insert("defaultStyle",style);target.settings.insert("background","#FF223344");target.settings.insert("blankFactor",.7);
            auto newGeometry=geometry;newGeometry.canvasHeight=540;newGeometry.leadOpacity=39;target.settings.insert("output",newGeometry.json());
            target.environment.speed=31;target.environment.zoom=150;target.environment.follow=false;
            target.environment.mirrorX=true;target.environment.mirrorY=true;target.environment.enter=true;target.environment.showMarkers=true;
            auto customEdit=editKeys_;customEdit.keys[size_t(EditAction::Save)]=QKeySequence(Qt::Key_F2);
            target.localShortcuts.insert("edit",QJsonArray::fromStringList(encodeEditKeys(customEdit)));
            auto targetOps=operatorKeys_;targetOps.speedSteps={4,9};
            target.localShortcuts.insert("operator",QJsonArray::fromStringList(encodeOperatorKeys(targetOps,lineKeys_)));
            const auto oldDigest=scriptDigest();const auto docIdentity=editor_->document();const auto oldPosition=playback_.position();
            const auto oldReadOffset=readOffset();
            auto bad=target;auto keyArray=bad.localShortcuts.value("edit").toArray();keyArray[0]="F5";bad.localShortcuts.insert("edit",keyArray);
            check(!applyPresetValue(bad,why)&&scriptDigest()==oldDigest&&editor_->document()==docIdentity,"invalid preset keys rejected before document change");
            playback_.toggle();check(!applyPresetValue(target,why)&&scriptDigest()==oldDigest,"playing preset apply refused");playback_.pause();
            check(startOutput()&&renderReady()&&!applyPresetValue(target,why)&&scriptDigest()==oldDigest,"active output preset apply refused");
            stopOutputImmediately();check(!output_||!output_->isVisible(),"preset guard output closed");
            auto next=catalog.catalog;check(next.add("Apply fixture",target)&&preset::writeCatalog(catalog,next).ok(),"save target for actual apply dialog");
            bool applyClicked=false,inlinePresetRefresh=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *list=d->findChild<QComboBox*>("presetList");auto *apply=d->findChild<QPushButton*>("presetApply");
                if(!list||!apply){d->reject();return;}
                list->setCurrentIndex(list->findData("Apply fixture"));
                if(!apply->isEnabled()){d->reject();return;}
                QTimer::singleShot(0,d,[]{if(auto *confirm=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))confirm->button(QMessageBox::Yes)->click();});
                apply->click();applyClicked=true;
                if(d->isVisible()){
                    auto *nav=d->findChild<QListWidget*>("settingsNavigation");
                    auto *step=d->findChild<QSpinBox*>("speedStep1");
                    auto *marker=d->findChild<QCheckBox*>("showOutputMarkers");
                    auto *geometry=d->findChild<QLabel*>("geometryEffective");
                    auto *status=d->findChild<QLabel*>("presetStatus");
                    inlinePresetRefresh=nav&&nav->currentRow()==2&&step&&step->value()==targetOps.speedSteps[0]&&marker&&marker->isChecked()==target.environment.showMarkers&&
                        geometry&&outputGeometry_&&geometry->text().contains(QString::number(outputGeometry_->canvasHeight))&&status&&status->text().contains(QStringLiteral("적용 완료"));
                    if(nav){nav->setCurrentRow(1);inlinePresetRefresh=inlinePresetRefresh&&step&&step->isVisible();}
                    d->reject();
                }
            });
            const bool applied=showProductSettings(2);
            check(applied&&applyClicked&&waitLayout(),"actual preset apply button confirms and publishes");
            check(inlinePresetRefresh,"preset apply retains settings window and refreshes geometry, markers and shortcut fields");
            log<<"UI_SETTINGS_INLINE_PASS keys=1 conflict=1 navigation=1 discard=1 presets=1 refresh=1 diagnostics=1\n";log.flush();
            check(editor_->document()==docIdentity&&editor_->toPlainText()==beforeText&&editor_->textCursor().anchor()==sel.anchor()&&editor_->textCursor().position()==sel.position()&&
                activeFile_&&beforeFile&&txt::sameStamp(*activeFile_,*beforeFile)&&cleanDigest_==beforeDigest&&dirtyCurrent()&&
                txt::readFile(sourcePath).bytes==savedSource.bytes,"apply preserves live text selection bound file and original bytes");
            check(currentBaseline().settings==target.settings&&fmtAt(0).foreground().color()==QColor("#FF3333")&&
                fmtAt(4).foreground().color()==QColor("#1122CC"),"applied global settings and retained local color");
            preset::Value current;check(capturePreset(current,why)&&current.json()==target.json()&&playback_.mode()==Playback::Mode::Paused&&(!output_||!output_->isVisible()),"all environment and local shortcut settings applied without autoplay");
            check(oldPosition==0||playback_.position()>0||oldReadOffset==0,"apply retains logical reading progress");
            {QSettings cfg(presetSettingsOverride_,QSettings::IniFormat);OperatorKeys o;LineKeys l;EditKeys e;
             check(decodeOperatorKeys(cfg.value("OperatorKeysV1/table").toStringList(),o,l)&&decodeEditKeys(cfg.value("EditKeysV1/table").toStringList(),o,l,e)&&
                encodeEditKeys(e)==encodeEditKeys(customEdit)&&o.speedSteps==targetOps.speedSteps&&readMarkerVisibility(cfg),"applied shortcuts speed steps and marker preferences persisted together");}
            editor_->undo();check(waitLayout()&&scriptDigest()==oldDigest&&editor_->document()->isUndoAvailable(),"single undo restores document settings and earlier history");
            editor_->redo();check(waitLayout()&&currentBaseline().settings==target.settings&&fmtAt(0).foreground().color()==QColor("#FF3333"),"single redo restores document settings");
            // Exercise the actual manager file actions using isolated paths;
            // the native platform picker itself remains a physical test.
            const auto exchangeBefore=preset::readCatalog(presetPathOverride_);
            const auto exchangeDigest=scriptDigest(),exchangeClean=cleanDigest_;
            const auto exchangeRevision=recoveryRevision_;
            const auto exchangePosition=playback_.position();
            const auto exchangeUndo=editor_->document()->availableUndoSteps();
            const auto exchangeCursor=editor_->textCursor();
            const auto exchangeSettings=current.json();
            const auto exchangeLocal=txt::readFile(presetSettingsOverride_);
            const auto exchangeFile=box.filePath("exchange.txt");
            presetExportOverride_=exchangeFile;
            bool exportClicked=false,duplicateRefused=false,sourceRefused=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *list=d->findChild<QComboBox*>("presetList");auto *button=d->findChild<QPushButton*>("presetExport");auto *status=d->findChild<QLabel*>("presetStatus");
                if(!list||!button||!status){d->reject();return;}
                list->setCurrentIndex(list->findData("Apply fixture"));
                if(!button->isEnabled()){d->reject();return;}
                button->click();exportClicked=status->text().contains(QStringLiteral("내보내기 완료"));
                const auto exported=txt::readFile(exchangeFile);
                button->click();duplicateRefused=status->text().contains(QStringLiteral("내보내기 실패"))&&txt::sameStamp(exported.stamp,txt::readFile(exchangeFile).stamp);
                presetExportOverride_=sourcePath;button->click();
                sourceRefused=status->text().contains(QStringLiteral("내보내기 실패"))&&txt::readFile(sourcePath).bytes==savedSource.bytes;
                d->reject();
            });
            check(!showProductSettings(2)&&exportClicked&&duplicateRefused&&sourceRefused,"actual export button creates new TXT and refuses existing files");
            const auto exchange=txt::readFile(exchangeFile);const auto exportedPreset=preset::decodePortable(exchange.bytes);
            auto portableTarget=target;portableTarget.localShortcuts={};
            check(exchange.ok()&&exportedPreset.ok()&&exportedPreset.entry.name=="Apply fixture"&&
                exportedPreset.entry.value.json()==portableTarget.json()&&!exchange.bytes.contains("localShortcuts"),"exported TXT exact portable value without device keys");
            presetImportOverride_=exchangeFile;
            bool importReview=false,importClicked=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *button=d->findChild<QPushButton*>("presetImport");auto *status=d->findChild<QLabel*>("presetStatus");
                if(!button||!status||!button->isEnabled()){d->reject();return;}
                QTimer::singleShot(0,d,[&,d]{
                    if(auto *input=qobject_cast<QInputDialog*>(QApplication::activeModalWidget())){
                        input->setTextValue("Imported fixture");input->accept();
                        QTimer::singleShot(0,d,[&]{if(auto *review=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){
                            importReview=review->objectName()=="presetImportReview";review->button(QMessageBox::Yes)->click();}});
                    }
                });
                button->click();importClicked=status->text().contains(QStringLiteral("가져오기 완료"));d->reject();
            });
            check(!showProductSettings(2)&&importClicked&&importReview,"actual import button requires a new duplicate name and review");
            auto exchangeAfter=preset::readCatalog(presetPathOverride_);
            const int importedIndex=exchangeAfter.catalog.indexOf("Imported fixture");
            check(exchangeAfter.ok()&&importedIndex>=0&&exchangeAfter.catalog.entries.size()==exchangeBefore.catalog.entries.size()+1&&
                exchangeAfter.catalog.defaultName==exchangeBefore.catalog.defaultName&&
                exchangeAfter.catalog.entries[importedIndex].value.json()==portableTarget.json()&&
                exchangeAfter.catalog.entries[exchangeAfter.catalog.indexOf("Apply fixture")].value.json()==target.json(),"import adds only portable entry and keeps original and default");
            const auto legacyPath=box.filePath("legacy.json");
            const QByteArray legacyBytes=R"JSON({"format":"studio-prompter-preset","version":1,"name":"Legacy fixture","settings":{"fontSize":90,"canvasWidth":1920,"canvasHeight":1080,"targetSpeed":-12,"hotkeys":{"playPause":"Space"}}})JSON";
            check(txt::writeFileAtomic(txt::readFile(legacyPath).stamp,legacyBytes).ok(),"isolated legacy preset file created");
            presetImportOverride_=legacyPath;
            bool legacyReviewed=false,legacyCancelled=false,legacyImported=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *button=d->findChild<QPushButton*>("presetImport");auto *status=d->findChild<QLabel*>("presetStatus");
                if(!button||!status||!button->isEnabled()){d->reject();return;}
                QTimer::singleShot(0,d,[&]{if(auto *review=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){
                    legacyReviewed=review->objectName()=="presetImportReview"&&review->detailedText().contains("reverse speed")&&review->detailedText().contains("hotkeys");
                    review->button(QMessageBox::No)->click();}});
                button->click();legacyCancelled=txt::sameStamp(exchangeAfter.stamp,preset::readCatalog(presetPathOverride_).stamp);
                QTimer::singleShot(0,d,[]{if(auto *review=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))review->button(QMessageBox::Yes)->click();});
                button->click();legacyImported=status->text().contains(QStringLiteral("가져오기 완료"));d->reject();
            });
            check(!showProductSettings(2)&&legacyReviewed&&legacyCancelled&&legacyImported,"legacy import shows warnings, cancel preserves catalog, confirm imports");
            const auto legacyCatalog=preset::readCatalog(presetPathOverride_);const int legacyIndex=legacyCatalog.catalog.indexOf("Legacy fixture");
            check(legacyCatalog.ok()&&legacyIndex>=0&&legacyCatalog.catalog.entries[legacyIndex].value.environment.speed==0&&
                legacyCatalog.catalog.entries[legacyIndex].value.localShortcuts.isEmpty()&&legacyCatalog.catalog.defaultName==exchangeBefore.catalog.defaultName&&
                txt::readFile(legacyPath).bytes==legacyBytes,"legacy import preserves source and safe conversion");
            const auto badPath=box.filePath("bad.txt");
            check(txt::writeFileAtomic(txt::readFile(badPath).stamp,QByteArray("broken preset")).ok(),"invalid preset file fixture");
            presetImportOverride_=badPath;bool badRefused=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *button=d->findChild<QPushButton*>("presetImport");auto *status=d->findChild<QLabel*>("presetStatus");
                if(button&&status){button->click();badRefused=status->text().contains(QStringLiteral("가져오기 실패"));}d->reject();
            });
            check(!showProductSettings(2)&&badRefused&&txt::sameStamp(legacyCatalog.stamp,preset::readCatalog(presetPathOverride_).stamp),"invalid imported file cannot change catalog");
            check(capturePreset(current,why)&&current.json()==exchangeSettings&&scriptDigest()==exchangeDigest&&cleanDigest_==exchangeClean&&
                recoveryRevision_==exchangeRevision&&playback_.position()==exchangePosition&&editor_->document()->availableUndoSteps()==exchangeUndo&&
                editor_->textCursor().anchor()==exchangeCursor.anchor()&&editor_->textCursor().position()==exchangeCursor.position()&&
                activeFile_&&beforeFile&&txt::sameStamp(*activeFile_,*beforeFile)&&txt::readFile(sourcePath).bytes==savedSource.bytes&&
                txt::sameStamp(exchangeLocal.stamp,txt::readFile(presetSettingsOverride_).stamp)&&
                txt::sameStamp(exchange.stamp,txt::readFile(exchangeFile).stamp),"file exchange preserves live document, history, position, keys and source bytes");
            presetImportOverride_.clear();presetExportOverride_.clear();
            log<<"PRESET_EXCHANGE_PASS export=1 import=1 duplicate_name=1 legacy_review=1 cancel=1 source_protected=1 live_preserved=1 native_picker=pending\n";log.flush();
            const auto beforeReset=preset::readCatalog(presetPathOverride_);
            bool resetClicked=false;
            QTimer::singleShot(0,this,[&]{
                auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!d||d->objectName()!="productSettingsDialog"){if(d)d->reject();return;}
                auto *reset=d->findChild<QPushButton*>("presetFactoryReset");if(!reset){d->reject();return;}
                QTimer::singleShot(0,d,[]{if(auto *confirm=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))confirm->button(QMessageBox::Yes)->click();});
                reset->click();resetClicked=true;if(d->isVisible())d->reject();
            });
            check(showProductSettings(2)&&resetClicked&&waitLayout(),"actual confirmed factory reset");
            check(capturePreset(current,why)&&current.json()==factoryPreset().json()&&editor_->toPlainText()==beforeText&&
                fmtAt(0).foreground().color()==QColor("#FF3333")&&activeFile_&&txt::sameStamp(*activeFile_,*beforeFile)&&
                txt::sameStamp(beforeReset.stamp,preset::readCatalog(presetPathOverride_).stamp),"factory reset keeps text local styles file and entire catalog/default");
            // Startup path only accepts a clean initial document; named default
            // is applied without overwriting device preference storage.
            check(!applyStartupPreset(why),"startup preset cannot replace a bound dirty document");
            check(replaceDraft(txt::Script{},false,allow,fixtureWhy)&&waitLayout(),"preset sandbox file detached before startup");
            const auto localBefore=txt::readFile(presetSettingsOverride_);
            check(applyStartupPreset(why)&&waitLayout()&&!dirtyCurrent()&&!editor_->document()->isUndoAvailable()&&
                capturePreset(current,why)&&current.json()==captured.json()&&playback_.mode()==Playback::Mode::Paused&&
                txt::sameStamp(localBefore.stamp,txt::readFile(presetSettingsOverride_).stamp),"startup named default clean no autoplay no preference rewrite");
            presetPathOverride_.clear();presetSettingsOverride_.clear();
            log<<"PRESET_APPLY_PASS document=1 environment=1 local_keys=1 safety=1 undo_redo=1 factory=1 startup=1 catalog_preserved=1\n";log.flush();
        }
        // Actual control and display integration, deterministic tick input.
        {
            // Preset startup regression intentionally finishes with an empty
            // document; reading measurement needs a nonempty independent fixture.
            txt::Script readingFixture;
            readingFixture.text=QStringLiteral("낭독 시간 측정 테스트\n").repeated(20);
            QString readingWhy;
            check(replaceDraft(readingFixture,false,allow,readingWhy)&&waitLayout(),"reading time independent nonempty fixture");
            playback_.pause();playback_.setSpeed(10);goStart();
            check(waitLayout()&&snapshot_&&playback_.end()>0,"reading time real layout fixture");
            refreshReadingTimes();
            check(until([&]{return readingTimes_&&readingTimes_->height()==readingTimes_->minimumHeight()&&
                readingTimes_->minimumHeight()==readingTimes_->maximumHeight();}),"reading time row reserves fixed height");
            const auto timeWindowSize=size();const auto timePreviewSize=previewWindow_->size();
            const auto timeLabelSize=readingTimes_->size();
            check(readingTimes_&&readingTitles_[0]->text()==QStringLiteral("전체 예상")&&
                readingState_->text().contains(QStringLiteral("측정 대기"))&&readingValues_[0]->text()!="--:--:--"&&readingValues_[1]->text()!="--:--:--","reading time label current geometry estimate");
            const std::array<QString,4> expectedColors{"#95b5ed","#95b5ed","#72e5b2","#ffce81"};
            std::array<QSize,4> timeValueSizes;
            for(size_t i=0;i<4;++i){
                auto *v=readingValues_[i];timeValueSizes[i]=v->size();
                check(v->isVisible()&&v->minimumWidth()==v->maximumWidth()&&v->styleSheet()==QStringLiteral("color:%1;").arg(expectedColors[i])&&v->accessibleName()==readingTitles_[i]->text(),"reading clock fixed width color and accessible label");
                const auto prior=v->text();v->setText(readingDuration(359999999.0));QCoreApplication::processEvents(QEventLoop::AllEvents,10);
                check(v->size()==timeValueSizes[i]&&v->fontMetrics().horizontalAdvance(v->text())<=v->contentsRect().width(),"maximum supported duration fits clock without resizing");
                v->setText(prior);
            }
            check(readingValues_[2]->font().pixelSize()>readingValues_[0]->font().pixelSize()&&readingValues_[3]->font().pixelSize()>readingValues_[1]->font().pixelSize(),"actual and elapsed clocks emphasized");
            play_->click();playback_.advance(.1);play_->click();playback_.advance(.1);
            refreshReadingTimes();
            check(playback_.reading().started&&playback_.reading().fromStart&&playback_.reading().movingSeconds>=.09&&
                playback_.reading().elapsedSeconds>playback_.reading().movingSeconds&&readingState_->text().contains(QStringLiteral("일시정지")),"actual play/pause controls and elapsed label");
            speed_->setValue(0);refreshReadingTimes();
            check(readingState_->text().contains(QStringLiteral("속도 0"))&&readingValues_[0]->text()=="--:--:--"&&readingValues_[1]->text()=="--:--:--","zero speed label unavailable");
            timeline_->setValue(5000);refreshReadingTimes();
            check(playback_.reading().manual&&readingState_->text().contains(QStringLiteral("수동 이동")),"actual timeline movement marks partial session");
            playback_.protectedDecrease(2);refreshReadingTimes();
            check(readingTitles_[1]->text()==QStringLiteral("처음까지")&&readingState_->text().contains(QStringLiteral("역재생")),"reverse estimate label");
            QCoreApplication::processEvents(QEventLoop::AllEvents,50);
            check(size()==timeWindowSize&&previewWindow_->size()==timePreviewSize&&readingTimes_->size()==timeLabelSize,
                "reading status changes cannot resize native preview or main window");
            goStart();check(!playback_.reading().started&&readingState_->text().contains(QStringLiteral("측정 대기")),"start control resets reading record");
            for(size_t i=0;i<4;++i)check(readingValues_[i]->size()==timeValueSizes[i],"reading clock geometry stable over all state changes");
            log<<"READING_TIME_UI_PASS estimate=1 play_pause=1 zero=1 manual=1 reverse=1 reset=1\n";log<<"UI_TRANSPORT_PASS clocks=4 colors=1 fixed_geometry=1 emphasis=1\n";log.flush();
        }
        // Actual nonmodal history UI and live controller on isolated storage.
        {
            QTemporaryDir root;check(root.isValid(),"history isolated root");
            historyDirectory_=root.filePath("history-v1");QString why;
            txt::Script fixture;fixture.text=QStringLiteral("재생 기록 시험\n").repeated(20);
            check(replaceDraft(fixture,false,allow,why)&&waitLayout(),"history independent live fixture");
            goStart();playback_.setSpeed(10);play_->click();playback_.advance(.1);
            check(historyCapture_.active()&&historyCatalog_.records.isEmpty(),"live start snapshots without writing");
            button("readingHistory")->click();
            check(historyDialog_->isVisible()&&!historyDialog_->isModal()&&playback_.mode()==Playback::Mode::Forward,"history opens modeless without pausing");
            check(until([&]{return historyReady_&&!historyBusy();})&&historyTable_->rowCount()==0,"async empty history");
            historyDialog_->close();check(playback_.mode()==Playback::Mode::Forward,"close history does not pause");
            play_->click();playback_.advance(.1);refreshControls();
            check(historyCapture_.active()&&!historyBusy(),"pause keeps live capture");
            check(!replaceDraft(fixture,false,[]{return false;},why)&&historyCapture_.active(),"canceled replacement retains capture");
            goStart();check(until([&]{return !historyBusy();})&&historyCatalog_.records.size()==1&&historyCatalog_.records.first().result()==history::Result::Abandoned,"reset records once");
            goStart();check(!historyBusy()&&historyCatalog_.records.size()==1,"repeated reset no duplicate");
            playback_.setSpeed(10);play_->click();playback_.advance(.1);
            check(replaceDraft(fixture,false,allow,why)&&waitLayout()&&until([&]{return !historyBusy();})&&historyCatalog_.records.size()==2,"confirmed replacement records once");
            goStart();playback_.setSpeed(10);play_->click();playback_.advance(.1);
            historyFinalize(history::Boundary::NormalQuit);playback_.pause();
            check(until([&]{return !historyBusy();})&&historyCatalog_.records.size()==3,"normal quit boundary queues record");
            // Deterministic actual engine transitions, isolated from layout
            // publication: short temporary end, no event processing between
            // control press and simulated monotonic interval.
            goStart();const double originalEnd=playback_.end();
            playback_.setEnd(90);playback_.setRampSeconds(0);playback_.setSpeed(100);play_->click();
            playback_.advance(.11);historyObserve();
            check(playback_.reading().fullRun()&&!historyCapture_.active(),"natural completion finalizes live full round");
            play_->click();check(historyCapture_.active()&&!playback_.reading().finished,"replay creates new capture");
            playback_.advance(.02);goStart();
            playback_.manualSeek(80);play_->click();playback_.advance(.02);historyObserve();
            check(playback_.reading().finished&&!playback_.reading().fullRun(),"midpoint natural completion partial");
            playback_.setEnd(originalEnd);playback_.setRampSeconds(.3);playback_.setSpeed(10);goStart();
            check(until([&]{return !historyBusy();})&&historyCatalog_.records.size()==6,"natural complete replay reset and partial persisted");
            button("readingHistory")->click();
            check(until([&]{return !historyBusy()&&historyTable_->rowCount()==6;}),"history table loaded newest records");
            historyFilter_->setText("not present");check(historyTable_->rowCount()==0,"name filter");
            historyFilter_->clear();historyStatusFilter_->setCurrentIndex(1);check(historyTable_->rowCount()==1,"completed status filter");
            historyStatusFilter_->setCurrentIndex(2);check(historyTable_->rowCount()==1,"partial status filter");
            historyStatusFilter_->setCurrentIndex(3);check(historyTable_->rowCount()==4,"abandoned filter");
            historyTable_->item(0,0)->setCheckState(Qt::Checked);
            historyStatusFilter_->setCurrentIndex(0);check(checkedHistory().isEmpty(),"filter clears selection");
            historyTable_->item(0,0)->setCheckState(Qt::Checked);
            bool defaultNo=false;
            const auto answer=[&](QMessageBox::StandardButton value){
                QTimer::singleShot(0,this,[&,value]{if(auto *d=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){
                    defaultNo=d->defaultButton()==d->button(QMessageBox::No)&&d->escapeButton()==d->button(QMessageBox::No);
                    if(auto *b=d->button(value))b->click();else d->reject();
                }});
            };
            check(historyDelete_->isEnabled(),"selected deletion enabled");
            answer(QMessageBox::No);historyDelete_->click();check(defaultNo&&!historyBusy()&&historyCatalog_.records.size()==6,"delete defaults to No and cancel preserves");
            answer(QMessageBox::Yes);historyDelete_->click();
            check(until([&]{return !historyBusy()&&historyCatalog_.records.size()==5;})&&historyTable_->rowCount()==5,"single delete persists");
            historyTable_->item(0,0)->setCheckState(Qt::Checked);historyTable_->item(1,0)->setCheckState(Qt::Checked);
            answer(QMessageBox::Yes);historyDelete_->click();check(until([&]{return !historyBusy()&&historyCatalog_.records.size()==3;}),"multiple delete persists");
            historyFilter_->setText("not present");answer(QMessageBox::Yes);historyDeleteAll_->click();
            check(until([&]{return !historyBusy()&&historyCatalog_.records.isEmpty();}),"all delete ignores filter");
            check(history::Store(historyDirectory_).read().ok()&&history::Store(historyDirectory_).read().catalog.records.isEmpty(),"deleted history reload");
            historyDialog_->close();goStart();drainHistory();historyDirectory_.clear();
            log<<"UI_HISTORY_PASS modeless=1 live=1 pause=1 reset=1 replacement=1 natural=1 replay=1 filters=1 cancel=1 delete=1\n";log.flush();
        }
        // Destructor cancels and joins in-flight worker; CI process exit is the final check.
        editor_->setPlainText(text+" FINAL");startLayout();
        log<<"INTEGRATION_PASS checks="<<checks<<"\n";log.flush();return 0;
    }catch(const std::exception &e){log<<"INTEGRATION_FAIL "<<e.what()<<"\n";log.flush();return 1;}
}

static void applyProductTheme(QApplication &app){
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p; p.setColor(QPalette::Window,QColor("#15171b"));p.setColor(QPalette::WindowText,QColor("#e8e9ec"));
    p.setColor(QPalette::Base,QColor("#202329"));p.setColor(QPalette::AlternateBase,QColor("#292d34"));
    p.setColor(QPalette::Text,QColor("#e8e9ec"));p.setColor(QPalette::Button,QColor("#292d34"));p.setColor(QPalette::ButtonText,QColor("#e8e9ec"));
    p.setColor(QPalette::Highlight,QColor("#397abd"));p.setColor(QPalette::HighlightedText,Qt::white);
    p.setColor(QPalette::ToolTipBase,QColor("#30343c"));p.setColor(QPalette::ToolTipText,QColor("#e8e9ec"));
    p.setColor(QPalette::Disabled,QPalette::Text,QColor("#818895"));p.setColor(QPalette::Disabled,QPalette::ButtonText,QColor("#818895"));
    app.setPalette(p);
    app.setStyleSheet(QStringLiteral(R"QSS(
QPushButton { background:#292d34; border:1px solid #414650; border-radius:5px; padding:5px 9px; }
QPushButton:hover { background:#353c46; }
QPushButton:pressed { background:#31465c; border-color:#83b8ec; }
QPushButton:checked { background:#31465c; border-color:#6599c9; color:#e7f2ff; }
QPushButton[primary="true"] { background:#326eb8; border-color:#528bd0; color:white; font-weight:600; }
QPushButton#output[outputLive="true"] { background:#713a42; border-color:#ce7380; color:#ffffff; font-weight:600; }
QPushButton:disabled { background:#202329; color:#818895; border-color:#30343b; }
QPushButton#output:disabled { background:#34313a; color:#b9b2bf; border-color:#605360; }
QWidget#productHeader { background:#1b1e24; border:1px solid #343943; border-radius:5px; }
QWidget#formatToolbar,QWidget#colorActionToolbar { background:#22252c; border:1px solid #343943; border-radius:5px; }
QWidget#formatToolbar QPushButton#bold,QWidget#formatToolbar QPushButton#italic,QWidget#formatToolbar QPushButton#underline,QWidget#formatToolbar QPushButton#strike,
QWidget#formatToolbar QPushButton#undoEdit,QWidget#formatToolbar QPushButton#redoEdit,QWidget#formatToolbar QPushButton#alignLeft,QWidget#formatToolbar QPushButton#alignCenter,QWidget#formatToolbar QPushButton#alignRight { padding:4px 5px; }
QLabel#alignmentStatus { color:#bac7d8; }
QLabel#mixedFormat { color:#bac7d8; background:#191c22; border:1px solid #343943; border-radius:4px; }
QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox { background:#252930; border:1px solid #414650; border-radius:4px; padding:4px; }
QPushButton:focus,QLineEdit:focus,QComboBox:focus,QSpinBox:focus,QDoubleSpinBox:focus { border-color:#83b8ec; }
QCheckBox:focus,QListWidget:focus,QTableWidget:focus { outline:1px solid #83b8ec; }
QListWidget#settingsNavigation { background:#202329; border:1px solid #414650; border-radius:5px; }
QListWidget#settingsNavigation::item:selected { background:#31465c; color:#e7f2ff; }
QLabel#productBrand { color:#edf0f5; font-weight:700; }
QLabel#fileStatus,QLabel#testNotice { color:#c4aa80; }
QLabel#paneTitle { color:#e8e9ec; font-weight:600; }
QWidget#editorPane,QWidget#previewPane { background:#202329; }
QWidget#editorPaneHeader,QWidget#previewPaneHeader,QWidget#seekBar,QWidget#transportBar,QWidget#readingTimes { background:#1b1e24; border:1px solid #343943; border-radius:5px; }
QLabel[readingCaption="true"],QLabel#seekTitle,QLabel#progressPercent,QLabel#readingState { color:#bac7d8; }
QWidget#readingCell { background:#22252c; border-radius:4px; }
QTextEdit#scriptEditor { background:#202329; border:1px solid #363a42; selection-background-color:#397abd; }
QSplitter::handle { background:#30343c; }
QSplitter::handle:hover { background:#5b9de1; }
QTabWidget::pane { border:1px solid #414650; }
QTabBar::tab { background:#252930; padding:8px 12px; }
QTabBar::tab:selected { background:#31465c; }
)QSS"));
}
int main(int argc,char **argv){QApplication app(argc,argv);applyProductTheme(app);app.setApplicationName("StudioPrompterEngineLab");app.setApplicationVersion(QStringLiteral(PROMPTER_LAB_VERSION));app.setOrganizationName("StudioPrompterV2Lab");
    const auto args=app.arguments();const int test=args.indexOf("--integration");
    Lab lab(test>=0?txt::OutputSchema::Classic:txt::OutputSchema::Geometry);
    const int probe=args.indexOf("--recovery-probe");
    if(probe>=0){
        if(probe+2>=args.size())return 2;
        const auto mode=args[probe+2];if(mode!="write"&&mode!="restore")return 2;
        lab.show();
        QTimer::singleShot(0,&app,[&]{const int result=lab.recoveryProbe(args[probe+1],mode);if(result>=0)app.exit(result);});
        return app.exec();
    }
    const int dpiProbe=args.indexOf("--ui-dpi-probe");
    if(dpiProbe>=0){
        if(dpiProbe+1>=args.size())return 2;
        QFile report(args[dpiProbe+1]);if(!report.open(QIODevice::WriteOnly|QIODevice::Text|QIODevice::Truncate))return 2;
        QTextStream log(&report);lab.show();
        QTimer::singleShot(0,&app,[&]{app.exit(lab.uiDpiProbe(log));});return app.exec();
    }
    if(test<0&&!args.contains("--smoke")&&!lab.startUserRecovery())return 0;
    lab.show();
    if(test>=0){
        if(test+1>=args.size())return 2;
        QFile report(args[test+1]);if(!report.open(QIODevice::WriteOnly|QIODevice::Text|QIODevice::Truncate))return 2;
        QTextStream log(&report);
        QTimer::singleShot(0,&app,[&]{const int result=lab.integration(log);app.exit(result);});
        return app.exec(); // Keep report and stream alive until integration finishes.
    }else if(args.contains("--smoke"))QTimer::singleShot(500,&app,&QCoreApplication::quit);
    return app.exec();}
