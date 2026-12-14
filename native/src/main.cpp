#include "document.hpp"
#include "layout.hpp"
#include "playback.hpp"
#include "surface.hpp"
#include "async_layout.hpp"
#include "frame_meter.hpp"
#include <QApplication>
#include <QWidget>
#include <QTextEdit>
#include <QTextBlock>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QColorDialog>
#include <QCheckBox>
#include <QSlider>
#include <QSplitter>
#include <QQuickWindow>
#include <QElapsedTimer>
#include <QTimer>
#include <QKeyEvent>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QScreen>
#include <QSignalBlocker>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeySequenceEdit>
#include <QSettings>
#include <QScrollBar>
#include <QWheelEvent>
#include <QKeySequence>
#include <array>
#include <QClipboard>
#include <QFile>
#include <QTextStream>
#include <QThread>
#include <QEventLoop>
#include <QSGRendererInterface>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <memory>
#include <functional>
using namespace prompter;

// Preserve current paragraph attributes across consecutive Enter presses.
class ScriptEdit final : public QTextEdit {
public:
    using QTextEdit::QTextEdit;
    std::function<void()> userScroll;
protected:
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
struct LineKeys {
    std::array<QKeySequence,4> keys{QKeySequence(Qt::SHIFT|Qt::Key_Up),QKeySequence(Qt::SHIFT|Qt::Key_Down),QKeySequence(Qt::SHIFT|Qt::ALT|Qt::Key_Up),QKeySequence(Qt::SHIFT|Qt::ALT|Qt::Key_Down)};
    std::array<int,2> counts{1,10};
    bool valid()const{
        const std::array<QKeySequence,5> fixed{QKeySequence(Qt::Key_Space),QKeySequence(Qt::Key_Left),QKeySequence(Qt::Key_Right),QKeySequence(QKeyCombination(reverseModifier(),Qt::Key_Left)),QKeySequence(Qt::Key_Backspace)};
        for(int i=0;i<4;++i){
            if(keys[i].count()!=1||keys[i].isEmpty()||keys[i][0].key()==Qt::Key_unknown)return false;
            for(int j=0;j<i;++j)if(normalizedShortcut(keys[i])==normalizedShortcut(keys[j]))return false;
            for(const auto &k:fixed)if(normalizedShortcut(keys[i])==k)return false;
        }
        return counts[0]>=1&&counts[0]<=100&&counts[1]>=1&&counts[1]<=100;
    }
    int delta(const QKeySequence &k)const{for(int i=0;i<4;++i)if(normalizedShortcut(keys[i])==normalizedShortcut(k))return (i%2?1:-1)*counts[i/2];return 0;}
};
class Lab final : public QWidget {
public:
    Lab(){
        setWindowTitle(QStringLiteral("Studio Prompter PRO 2.0 — ENGINE LAB (PHASE 04 R5 · v0.4.5)"));resize(1280,760);
        auto *main=new QVBoxLayout(this);auto *top=new QHBoxLayout;
        main->addWidget(new QLabel(QStringLiteral("핵심 엔진 검증용 · 실제 방송 사용 금지 · 저장 기능 미구현")));
        main->addLayout(top);
        auto *font=new QFontComboBox;font->setObjectName("font");top->addWidget(font);
        auto *size=new QSpinBox;size->setObjectName("size");size->setRange(12,160);size->setValue(45);top->addWidget(new QLabel(QStringLiteral("크기")));top->addWidget(size);
        auto *bold=new QCheckBox(QStringLiteral("굵게"));bold->setObjectName("bold");top->addWidget(bold);
        auto *color=new QPushButton(QStringLiteral("색상"));color->setObjectName("color");top->addWidget(color);
        auto *spacing=new QDoubleSpinBox;spacing->setObjectName("spacing");spacing->setRange(-10,40);spacing->setSingleStep(.5);top->addWidget(new QLabel(QStringLiteral("자간")));top->addWidget(spacing);
        auto *row=new QDoubleSpinBox;row->setObjectName("row");row->setRange(.5,5);row->setValue(1.5);row->setSingleStep(.1);top->addWidget(new QLabel(QStringLiteral("행간")));top->addWidget(row);
        auto *blank=new QDoubleSpinBox;blank->setObjectName("blank");blank->setRange(0,10);blank->setValue(DefaultBlankFactor);blank->setSingleStep(.1);blank->setToolTip(QStringLiteral("모든 빈 줄에 적용합니다. 특정 빈 줄은 해당 줄의 줄바꿈을 선택한 뒤 행간으로 조절하세요."));top->addWidget(new QLabel(QStringLiteral("전체 빈 줄")));top->addWidget(blank);
        auto *center=new QPushButton(QStringLiteral("중앙 정렬"));top->addWidget(center);
        auto *editorOptions=new QHBoxLayout;
        followEditorToggle_=new QCheckBox(QStringLiteral("재생 중 편집창 따라가기"));
        followEditorToggle_->setObjectName("followEditor");followEditorToggle_->setChecked(true);
        followEditorToggle_->setToolTip(QStringLiteral("끄면 재생 중 편집창을 자유롭게 스크롤할 수 있습니다. 켜면 현재 읽는 줄을 중앙으로 추적합니다. 정지 중 동기화와 송출에는 영향을 주지 않습니다."));
        editorOptions->addWidget(followEditorToggle_);editorOptions->addStretch();main->addLayout(editorOptions);
        auto *split=new QSplitter;main->addWidget(split,1);
        editor_=new ScriptEdit;editor_->setAcceptRichText(false);
        QFont start=QApplication::font();start.setPixelSize(45);editor_->document()->setDefaultFont(start);
        editor_->setPlainText(QStringLiteral("안녕하세요. 여러분.\n오늘 방송을 시작하겠습니다.\n\n이 문장은 글자별 서식을 시험하는 문장입니다.\n\n여러분과 함께하는 시간을 소개합니다.\n한글과 English 123을 함께 확인합니다.\n마지막 문장입니다."));
        applyAlignment(*editor_->document(),QTextCursor(editor_->document()),Qt::AlignHCenter);
        split->addWidget(editor_);
        auto *view=new QQuickWindow;view->setColor(QColor("#343a44"));previewWindow_=view;preview_=makeSurface(view);
        preview_->setNavigation([this](double delta){previewNavigate(delta);},[this]{return playback_.mode()==Playback::Mode::Paused;});attachMeter(view,previewMeter_);
        auto *container=QWidget::createWindowContainer(view);container->setMinimumWidth(300);split->addWidget(container);split->setSizes({600,600});
        auto *controls=new QHBoxLayout;main->addLayout(controls);
        play_=new QPushButton(QStringLiteral("재생"));controls->addWidget(play_);
        auto *zero=new QPushButton(QStringLiteral("처음"));controls->addWidget(zero);
        speed_=new QSpinBox;speed_->setRange(0,100);speed_->setObjectName("speed");speed_->setValue(10);controls->addWidget(new QLabel(QStringLiteral("속도")));controls->addWidget(speed_);
        auto *minus=new QPushButton("−");auto *plus=new QPushButton("+");controls->addWidget(minus);controls->addWidget(plus);
        auto *lead=new QCheckBox(QStringLiteral("리드선"));lead->setObjectName("lead");lead->setChecked(true);controls->addWidget(lead);
        auto *enter=new QCheckBox(QStringLiteral("↵ Enter"));enter->setObjectName("enter");controls->addWidget(enter);
        auto *mirror=new QCheckBox(QStringLiteral("좌우반전"));mirror->setObjectName("mirror");controls->addWidget(mirror);
        auto *mirrorY=new QCheckBox(QStringLiteral("상하반전"));mirrorY->setObjectName("mirrorY");controls->addWidget(mirrorY);
        auto *output=new QPushButton(QStringLiteral("송출 테스트창"));output->setObjectName("output");controls->addWidget(output);
        auto *longText=new QPushButton(QStringLiteral("10만 자 시험 대본"));longText->setObjectName("longText");controls->addWidget(longText);
        controls->addStretch();
        auto *settings=new QPushButton(QStringLiteral("줄 이동 설정"));settings->setObjectName("lineSettings");controls->addWidget(settings);
        connect(settings,&QPushButton::clicked,this,[this]{editLineKeys();});
        keyHint_=new QLabel;keyHint_->setWordWrap(true);main->addWidget(keyHint_);
        loadLineKeys();updateKeyHint();
        timeline_=new QSlider(Qt::Horizontal);timeline_->setRange(0,10000);main->addWidget(timeline_);
        status_=new QLabel;main->addWidget(status_);metrics_=new QLabel;metrics_->setWordWrap(true);main->addWidget(metrics_);
        auto *copyMetrics=new QPushButton(QStringLiteral("진단 정보 복사"));main->addWidget(copyMetrics);
        connect(copyMetrics,&QPushButton::clicked,this,[this]{QApplication::clipboard()->setText(QStringLiteral("Engine Lab %1 · Qt %2 · %3\n").arg(QCoreApplication::applicationVersion(),QString::fromLatin1(qVersion()),QGuiApplication::platformName())+status_->text()+"\n"+QStringLiteral("재생 중 편집창 따라가기: %1\n").arg(followEditorToggle_->isChecked()?QStringLiteral("ON"):QStringLiteral("OFF"))+metrics_->text());});
        connect(longText,&QPushButton::clicked,this,[this]{if(!editor_->document()->isEmpty()&&QMessageBox::question(this,QStringLiteral("시험 대본"),QStringLiteral("현재 대본을 시험 대본으로 교체할까요? 저장 기능은 없습니다."))!=QMessageBox::Yes)return;playback_.reset();QString t;for(int i=0;t.size()<100000;++i)t+=QStringLiteral("%1 번째 문단입니다. 한글과 English 123을 함께 확인합니다. 안정적인 송출을 검증합니다.\n\n").arg(i+1);editor_->setPlainText(t);applyAlignment(*editor_->document(),QTextCursor(editor_->document()),Qt::AlignHCenter);});
        // Editor cursor selection remains available when toolbar takes focus.
        auto fmt=[this](const QTextCharFormat &f){applyCharacter(*editor_->document(),editor_->textCursor(),f);};
        connect(font,&QFontComboBox::currentFontChanged,this,[fmt](const QFont &f){QTextCharFormat c;c.setFontFamilies({f.family()});fmt(c);});
        connect(size,qOverload<int>(&QSpinBox::valueChanged),this,[fmt](int v){QTextCharFormat c;c.setProperty(QTextFormat::FontPixelSize,v);fmt(c);});
        connect(bold,&QCheckBox::toggled,this,[fmt](bool v){QTextCharFormat c;c.setFontWeight(v?QFont::Bold:QFont::Normal);fmt(c);});
        connect(color,&QPushButton::clicked,this,[this,fmt]{auto c=QColorDialog::getColor(Qt::white,this);if(c.isValid()){QTextCharFormat f;f.setForeground(c);fmt(f);}});
        connect(spacing,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[fmt](double v){QTextCharFormat c;c.setFontLetterSpacingType(QFont::AbsoluteSpacing);c.setFontLetterSpacing(v);fmt(c);});
        connect(row,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double v){applyRowFactor(*editor_->document(),editor_->textCursor(),v);});
        connect(center,&QPushButton::clicked,this,[this]{applyAlignment(*editor_->document(),editor_->textCursor(),Qt::AlignHCenter);});
        connect(blank,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double v){if(setBlankFactor(*editor_->document(),v))invalidateLayout();});
        connect(editor_,&QTextEdit::cursorPositionChanged,this,[this]{if(!syncing_&&editor_->hasFocus())followEditor(editor_->textCursor().position());});
        connect(followEditorToggle_,&QCheckBox::toggled,this,[this](bool enabled){
            followElapsed_=0;
            if(enabled&&playback_.mode()!=Playback::Mode::Paused)syncEditorFromPreview(false);
        });
        editor_->userScroll=[this]{followEditorScroll();};
        connect(editor_->verticalScrollBar(),&QScrollBar::sliderMoved,this,[this](int){followEditorScroll();});
        connect(editor_->document(),&QTextDocument::contentsChange,this,[this](int at,int removed,int added){if(snapshot_&&removed!=added)edits_.append(TextEdit{at,removed,added});});
        connect(editor_->document(),&QTextDocument::contentsChanged,this,[this]{invalidateLayout();});
        connect(play_,&QPushButton::clicked,this,[this]{pendingFollow_=-1;playback_.toggle();refreshControls();setFocus();});
        connect(zero,&QPushButton::clicked,this,[this]{goStart();setFocus();});
        connect(speed_,qOverload<int>(&QSpinBox::valueChanged),this,[this](int v){playback_.setSpeed(v);refreshControls();});
        connect(minus,&QPushButton::clicked,this,[this]{playback_.adjust(-2);refreshControls();setFocus();});
        connect(plus,&QPushButton::clicked,this,[this]{playback_.adjust(2);refreshControls();setFocus();});
        connect(lead,&QCheckBox::toggled,this,[this](bool v){lead_=v;options();});
        connect(enter,&QCheckBox::toggled,this,[this](bool v){enter_=v;options();});
        connect(mirror,&QCheckBox::toggled,this,[this](bool v){mirror_=v;options();});
        connect(mirrorY,&QCheckBox::toggled,this,[this](bool v){mirrorY_=v;options();});
        connect(output,&QPushButton::clicked,this,[this]{
            if(output_&&!output_->isVisible()){
                // A closed native surface may have lost its graphics resources.
                // Recreate the test window on reopen instead of reusing a stale scene graph.
                outSurface_=nullptr;output_.reset();outputMeter_=std::make_shared<FrameMeter>();
            }
            if(!output_){++outputSession_;output_=std::make_unique<QQuickWindow>();output_->setTitle(QStringLiteral("송출 엔진 테스트 — 정식 송출 아님"));output_->setColor(Qt::black);outSurface_=makeSurface(output_.get());attachMeter(output_.get(),outputMeter_);output_->resize(960,540);if(snapshot_)outSurface_->setSnapshot(snapshot_);}
            options();outSurface_->setPosition(playback_.position());output_->show();
        });
        connect(timeline_,&QSlider::sliderMoved,this,[this](int v){pendingFollow_=-1;playback_.seek(playback_.end()*v/10000.0);syncEditorFromPreview();});
        setFocusPolicy(Qt::StrongFocus);qApp->installEventFilter(this);
        changeClock_.start();startLayout();clock_.start();timer_.setTimerType(Qt::PreciseTimer);timer_.setInterval(8);
        connect(&timer_,&QTimer::timeout,this,[this]{tick();});timer_.start();
    }
    // Integration uses real widget slots and event loop; no test data written except the explicit report.
    int integration(QTextStream &log);
    ~Lab() override{qApp->removeEventFilter(this);timer_.stop();worker_.cancel();}
protected:
    bool eventFilter(QObject *obj,QEvent *event) override{
        // Switching apps/windows does not interrupt playback.
        if(event->type()!=QEvent::KeyPress&&event->type()!=QEvent::KeyRelease)return QWidget::eventFilter(obj,event);
        auto *e=static_cast<QKeyEvent*>(event);
        if(event->type()==QEvent::KeyRelease)return false; // signed reverse continues after modifier release
        QWidget *f=QApplication::focusWidget();
        if(f&&(qobject_cast<QTextEdit*>(f)||qobject_cast<QLineEdit*>(f)||qobject_cast<QAbstractSpinBox*>(f)||qobject_cast<QComboBox*>(f)||editor_->isAncestorOf(f)))return false;
        if(QApplication::activeModalWidget())return false;
        const auto shortcut=normalizedShortcut(QKeySequence(e->keyCombination()));
        const auto mods=shortcut[0].keyboardModifiers();
        if(mods==reverseModifier() && e->key()==Qt::Key_Left){pendingFollow_=-1;playback_.protectedDecrease(2);refreshControls();return true;}
        const int lines=lineKeys_.delta(shortcut);
        if(lines){moveLines(lines);return true;}
        if(mods!=Qt::NoModifier)return false;
        if(e->key()==Qt::Key_Backspace){if(!e->isAutoRepeat())goStart();return true;}
        if(e->key()==Qt::Key_Space&&!e->isAutoRepeat()){pendingFollow_=-1;playback_.toggle();refreshControls();return true;}
        if(e->key()==Qt::Key_Left||e->key()==Qt::Key_Right){playback_.adjust(e->key()==Qt::Key_Left?-2:2);refreshControls();return true;}
        return false;
    }
private:
    void loadLineKeys(){
        if(QCoreApplication::arguments().contains("--integration"))return;
        QSettings settings;settings.beginGroup("EngineLabLineKeysR1");LineKeys candidate;
        for(int i=0;i<4;++i)candidate.keys[i]=QKeySequence::fromString(settings.value(QString("key%1").arg(i),candidate.keys[i].toString(QKeySequence::PortableText)).toString(),QKeySequence::PortableText);
        for(int i=0;i<2;++i)candidate.counts[i]=settings.value(QString("count%1").arg(i),candidate.counts[i]).toInt();
        if(candidate.valid())lineKeys_=candidate;
    }
    void updateKeyHint(){
        keyHint_->setText(QStringLiteral("Space 재생/정지 · ←/→ 속도 · Ctrl+← 역방향 감속 · Backspace 처음 | %1 / %2 : %3줄 · %4 / %5 : %6줄")
            .arg(lineKeys_.keys[0].toString(QKeySequence::NativeText),lineKeys_.keys[1].toString(QKeySequence::NativeText)).arg(lineKeys_.counts[0])
            .arg(lineKeys_.keys[2].toString(QKeySequence::NativeText),lineKeys_.keys[3].toString(QKeySequence::NativeText)).arg(lineKeys_.counts[1]));
    }
    void editLineKeys(){
        QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("줄 이동 단축키 설정"));auto *form=new QFormLayout(&dialog);
        std::array<QKeySequenceEdit*,4> keys{};std::array<QSpinBox*,2> counts{};
        const std::array<QString,4> names{QStringLiteral("이동 1 — 이전"),QStringLiteral("이동 1 — 다음"),QStringLiteral("이동 2 — 이전"),QStringLiteral("이동 2 — 다음")};
        for(int i=0;i<4;++i){
            keys[i]=new QKeySequenceEdit(lineKeys_.keys[i],&dialog);keys[i]->setMaximumSequenceLength(1);form->addRow(names[i],keys[i]);
            if(i%2){counts[i/2]=new QSpinBox(&dialog);counts[i/2]->setRange(1,100);counts[i/2]->setValue(lineKeys_.counts[i/2]);form->addRow(QStringLiteral("한 번에 이동할 줄 수"),counts[i/2]);}
        }
        auto *reset=new QPushButton(QStringLiteral("기본값 복원"),&dialog);form->addRow(reset);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);form->addRow(buttons);
        connect(reset,&QPushButton::clicked,&dialog,[&]{LineKeys d;for(int i=0;i<4;++i)keys[i]->setKeySequence(d.keys[i]);for(int i=0;i<2;++i)counts[i]->setValue(d.counts[i]);});
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            LineKeys c;for(int i=0;i<4;++i)c.keys[i]=normalizedShortcut(keys[i]->keySequence());for(int i=0;i<2;++i)c.counts[i]=counts[i]->value();
            if(!c.valid()){QMessageBox::warning(&dialog,QStringLiteral("단축키 확인"),QStringLiteral("빈 키, 중복 키, 재생/속도/역재생/처음 단축키와 충돌하는 키는 사용할 수 없습니다."));return;}
            bool single=false;for(const auto &k:c.keys)if(k[0].keyboardModifiers()==Qt::NoModifier)single=true;
            if(single&&QMessageBox::question(&dialog,QStringLiteral("오조작 주의"),QStringLiteral("조합키가 아닌 단일 키로 줄 이동을 지정할까요? 방송 중 의도하지 않은 이동이 발생할 수 있습니다."))!=QMessageBox::Yes)return;
            lineKeys_=c;QSettings settings;settings.beginGroup("EngineLabLineKeysR1");
            for(int i=0;i<4;++i)settings.setValue(QString("key%1").arg(i),c.keys[i].toString(QKeySequence::PortableText));
            for(int i=0;i<2;++i)settings.setValue(QString("count%1").arg(i),c.counts[i]);
            settings.endGroup();settings.sync();updateKeyHint();dialog.accept();
        });dialog.exec();setFocus();
    }
    void goStart(){pendingFollow_=-1;playback_.reset();syncEditorFromPreview();refreshControls();}
    void moveLines(int n){
        if(!snapshot_)return;pendingFollow_=-1;
        double p=playback_.position();for(int i=0;i<std::abs(n);++i)p=snapshot_->step(p,n>0?1:-1);
        playback_.seek(p);syncEditorFromPreview();
    }
    void followEditor(int offset){
        if(syncing_||playback_.mode()!=Playback::Mode::Paused)return;
        if(!snapshot_||snapshot_->generation!=revision_){pendingFollow_=offset;return;}
        pendingFollow_=-1;playback_.seek(snapshot_->positionFor(offset));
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
        pendingFollow_=-1;playback_.seek(playback_.position()+delta);syncEditorFromPreview();
    }
    Surface *makeSurface(QQuickWindow *w){
        auto *s=new Surface(w->contentItem());auto resize=[s,w]{s->setSize(QSizeF(w->width(),w->height()));};
        connect(w,&QQuickWindow::widthChanged,s,resize);connect(w,&QQuickWindow::heightChanged,s,resize);resize();return s;
    }
    void options(){preview_->setOptions(enter_,lead_);if(outSurface_)outSurface_->setOptions(false,lead_,mirror_,mirrorY_);}
    void refreshControls(){const QSignalBlocker b(speed_);speed_->setMinimum(std::min(0,int(playback_.speed())));speed_->setValue(int(playback_.speed()));play_->setText(playback_.mode()==Playback::Mode::Paused?QStringLiteral("재생"):QStringLiteral("정지"));}
    static void attachMeter(QQuickWindow *w,const std::shared_ptr<FrameMeter> &meter){
        QObject::connect(w,&QQuickWindow::frameSwapped,w,[meter]{meter->mark();},Qt::DirectConnection);
    }
    void invalidateLayout(){
        ++revision_;layoutDirty_=true;changeClock_.restart();worker_.cancel();
        if(!syncing_&&editor_->hasFocus()&&playback_.mode()==Playback::Mode::Paused)pendingFollow_=editor_->textCursor().position();
    }
    void startLayout(){
        if(worker_.busy()||!layoutDirty_)return;
        layoutDirty_=false;
        try{QElapsedTimer capture;capture.start();auto input=captureLayout(*editor_->document());captureMs_=capture.nsecsElapsed()/1e6;worker_.start(std::move(input),revision_,snapshot_);}
        catch(const std::exception &e){layoutError_=QString::fromUtf8(e.what());}
    }
    void publishLayout(std::optional<LayoutResult> result){
        if(result&&result->generation==revision_&&!result->cancelled){
            if(result->snapshot){
                auto next=std::move(result->snapshot);
                const double position=snapshot_?remapPosition(*snapshot_,*next,playback_.position(),edits_):0;
                snapshot_=std::move(next);edits_.clear();playback_.setEnd(snapshot_->end);playback_.seek(position);
                if(pendingFollow_>=0&&playback_.mode()==Playback::Mode::Paused)playback_.seek(snapshot_->positionFor(pendingFollow_));
                pendingFollow_=-1;
                preview_->setSnapshot(snapshot_);if(outSurface_)outSurface_->setSnapshot(snapshot_);
                layoutError_.clear();layoutMs_=result->milliseconds;changeMs_=changeClock_.nsecsElapsed()/1e6;
            }else layoutError_=result->error;
        }
    }
    void pollLayout(){publishLayout(worker_.poll());startLayout();}
    static QString meterText(QQuickWindow *window,const std::shared_ptr<FrameMeter> &meter){
        if(!window||!window->isVisible())return QStringLiteral("미표시");
        const double hz=window->screen()?window->screen()->refreshRate():60;
        auto s=meter->read(hz);
        if(!s.samples)return QStringLiteral("측정 대기");
        return QStringLiteral("%1 FPS · p95 %2 ms · 최대 %3 ms · 지연 %4/%5 (주사율 %6 Hz)").arg(s.fps,0,'f',1).arg(s.p95,0,'f',1).arg(s.max,0,'f',1).arg(s.late).arg(s.samples).arg(hz,0,'f',0);
    }
    void tick(){
        const double dt=clock_.nsecsElapsed()/1e9;clock_.restart();const bool wasPlaying=playback_.mode()!=Playback::Mode::Paused;playback_.advance(dt);
        pollLayout();
        if(followEditorToggle_->isChecked()&&(wasPlaying||playback_.mode()!=Playback::Mode::Paused)){
            followElapsed_+=dt;if(followElapsed_>=.032){followElapsed_=0;syncEditorFromPreview(false);}
        }else followElapsed_=0;
        preview_->setPosition(playback_.position());if(outSurface_)outSurface_->setPosition(playback_.position());
        refreshControls();{QSignalBlocker b(timeline_);if(!timeline_->isSliderDown())timeline_->setValue(playback_.end()>0?int(10000*playback_.position()/playback_.end()):0);}
        if(!layoutError_.isEmpty())status_->setText(QStringLiteral("레이아웃 오류(기존 화면 유지): ")+layoutError_);
        else status_->setText(QStringLiteral("레이아웃 %1/%2 %3 · 위치 %4/%5 · 긴 정지 %6").arg(snapshot_?snapshot_->generation:0).arg(revision_).arg(worker_.busy()?QStringLiteral("계산 중"):QStringLiteral("반영됨")).arg(playback_.position(),0,'f',1).arg(playback_.end(),0,'f',1).arg(playback_.stalls()));
        if(++metricTick_%30==0){
            metrics_->setText(QStringLiteral("문서 복사 %1 ms · 계산 %2 ms · 변경→반영 %3 ms · 압축 캐시 %4 MiB · 재사용 문단 %5\n프리뷰: %6 | 송출: %7")
                .arg(captureMs_,0,'f',1).arg(layoutMs_,0,'f',1).arg(changeMs_,0,'f',1).arg(snapshot_?double(snapshot_->compressedBytes)/1048576:0,0,'f',1).arg(snapshot_?snapshot_->reusedBlocks:0).arg(meterText(previewWindow_,previewMeter_),meterText(output_.get(),outputMeter_)));
        }
    }
    QCheckBox *followEditorToggle_=nullptr;
    LineKeys lineKeys_;QLabel *keyHint_=nullptr;bool syncing_=false;int pendingFollow_=-1;double followElapsed_=0;
    ScriptEdit *editor_=nullptr;Surface *preview_=nullptr,*outSurface_=nullptr;QPushButton *play_=nullptr;QSpinBox *speed_=nullptr;QSlider *timeline_=nullptr;QLabel *status_=nullptr,*metrics_=nullptr;QQuickWindow *previewWindow_=nullptr;
    quint64 outputSession_=0;std::unique_ptr<QQuickWindow> output_;SnapshotPtr snapshot_;Playback playback_;QElapsedTimer clock_;QTimer timer_;
    AsyncLayout worker_;QVector<TextEdit> edits_;QElapsedTimer changeClock_;quint64 revision_=1;bool layoutDirty_=true,lead_=true,enter_=false,mirror_=false,mirrorY_=false;int metricTick_=0;QString layoutError_;double captureMs_=0,layoutMs_=0,changeMs_=0;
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
    auto settled=[&]{return snapshot_&&snapshot_->generation==revision_&&!worker_.busy()&&!layoutDirty_&&layoutError_.isEmpty();};
    auto waitLayout=[&]{return until(settled,90000);};
    auto spin=[&](const char *name){return findChild<QDoubleSpinBox*>(QString::fromLatin1(name));};
    auto button=[&](const char *name){return findChild<QPushButton*>(QString::fromLatin1(name));};
    auto toggle=[&](const char *name){return findChild<QCheckBox*>(QString::fromLatin1(name));};
    auto select=[&](int lo,int hi){QTextCursor c(editor_->document());c.setPosition(lo);c.setPosition(hi,QTextCursor::KeepAnchor);editor_->setTextCursor(c);};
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
        if(!snapshot_||!w||!surface||!w->isExposed())return result;
        const auto actual=w->grabWindow().convertToFormat(QImage::Format_RGB32);
        if(actual.isNull()||surface->width()<=0||surface->height()<=0)return result;
        const auto &snap=*snapshot_;const auto rect=surface->canvasRect();
        const double sx=actual.width()/surface->width(),sy=actual.height()/surface->height();
        QImage expected(actual.size(),QImage::Format_RGB32);expected.fill(Qt::black);
        const double shift=snap.height/2.0-pos;
        {
            QPainter p(&expected);p.setRenderHint(QPainter::SmoothPixmapTransform,true);
            p.scale(sx,sy);p.translate(rect.left(),rect.top());p.scale(rect.width()/snap.width,rect.height()/snap.height);
            if(surface==outSurface_&&mirror_){p.translate(snap.width,0);p.scale(-1,1);}
            if(surface==outSurface_&&mirrorY_){p.translate(0,snap.height);p.scale(1,-1);}
            p.setClipRect(QRectF(0,0,snap.width,snap.height));
            const auto range=snap.visibleRange(-shift,snap.height-shift);
            for(int i=range.first;i<range.second;++i){
                const auto &row=snap.rows[i];if(row.raster.isEmpty())continue;
                auto img=row.image(snap.width);if(!img.isNull())p.drawImage(QPointF(0,row.y+shift),img);
            }
        }
        const int left=std::max(0,int(std::ceil(rect.left()*sx))),right=std::min(actual.width(),int(std::floor(rect.right()*sx)));
        const int top=std::max(0,int(std::ceil(rect.top()*sy))),bottom=std::min(actual.height(),int(std::floor(rect.bottom()*sy)));
        const double lead=rect.center().y()*sy;
        for(int y=top;y<bottom;y+=2){
            if(std::abs(y-lead)<5*sy)continue;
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
        button("output")->click();
        check(renderReady(),"both surfaces render current generation and textured rows");
        log<<"GRAPHICS_API preview="<<int(previewWindow_->rendererInterface()->graphicsApi())<<" output="<<int(output_->rendererInterface()->graphicsApi())<<"\n";
        check(previewWindow_->rendererInterface()->graphicsApi()==QSGRendererInterface::Software&&output_->rendererInterface()->graphicsApi()==QSGRendererInterface::Software,"software scene graph backend");
        check(until([&]{return previewWindow_->isExposed()&&output_->isExposed()&&visibleInk(previewWindow_->grabWindow())&&visibleInk(output_->grabWindow());}),"both actual rendered images contain text pixels");
        auto rect=preview_->canvasRect();
        check(rect.width()>0&&std::abs(rect.width()/rect.height()-960.0/540)<.001,"preview canvas exact 16:9");
        auto previewImage=previewWindow_->grabWindow();
        const double sx=previewImage.width()/preview_->width(),sy=previewImage.height()/preview_->height();
        if(rect.top()>3||rect.left()>3){auto outside=previewImage.pixelColor(1,1);auto inside=previewImage.pixelColor(int(rect.center().x()*sx),int((rect.top()+2)*sy));check(outside.red()>15&&inside.red()<10,"preview outside distinct from black canvas");}
        else check(std::abs(rect.width()-preview_->width())<1&&std::abs(rect.height()-preview_->height())<1,"preview fits exactly when ratios match");
        toggle("enter")->setChecked(true);
        check(until([&]{return preview_->renderedMarks()>0&&outSurface_->renderedMarks()==0;}),"Enter overlay preview only");
        toggle("enter")->setChecked(false);
        check(until([&]{return preview_->renderedMarks()==0;}),"Enter overlay removed");
        select(0,3);spin("spacing")->setValue(5);
        findChild<QSpinBox*>("size")->setValue(64);toggle("bold")->setChecked(true);
        QTextCharFormat red;red.setForeground(QColor(Qt::red));applyCharacter(*editor_->document(),editor_->textCursor(),red);
        check(fmtAt(0).fontLetterSpacing()==5&&fmtAt(4).fontLetterSpacing()!=5&&fmtAt(0).intProperty(QTextFormat::FontPixelSize)==64&&fmtAt(4).intProperty(QTextFormat::FontPixelSize)!=64&&fmtAt(0).foreground().color()==QColor(Qt::red),"selected character spacing size weight color");
        check(waitLayout()&&renderReady(),"selected formatting reaches both renderers");
        select(0,0);spin("spacing")->setValue(2);
        check(fmtAt(0).fontLetterSpacing()==2&&fmtAt(4).fontLetterSpacing()==2&&fmtAt(0).foreground().color()==QColor(Qt::red)&&fmtAt(0).fontWeight()==QFont::Bold,"whole spacing overwrites only spacing");
        select(0,3);spin("row")->setValue(2);
        check(rowFactor(editor_->document()->begin())==2&&rowFactor(editor_->document()->begin().next())==DefaultRowFactor,"selected paragraph line height");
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
        check(playback_.mode()==Playback::Mode::Paused&&playback_.position()==before,"zero stops immediately");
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
        check(playback_.mode()==Playback::Mode::Paused&&playback_.speed()==0,"right reaches exact zero");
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
        auto c=editor_->textCursor();c.movePosition(QTextCursor::End);editor_->setTextCursor(c);editor_->setFocus();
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
        playback_.pause();editor_->clearFocus();setFocus();if(auto *f=QApplication::focusWidget())f->clearFocus();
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
        log<<"METRIC full_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" compressed="<<snapshot_->compressedBytes<<" indexed_rows="<<snapshot_->compactRows<<" raw_rows="<<snapshot_->rawRows<<"\n";log.flush();
        auto large=snapshot_;const int block=100;const int anchor=large->input.blocks[block].offset;
        select(0,0);playback_.seek(large->positionFor(anchor));QTextCursor insert(editor_->document());insert.setPosition(0);insert.insertText("X");
        check(waitLayout()&&renderReady()&&snapshot_->reusedBlocks>=editor_->document()->blockCount()-2,"100k incremental reuse live");
        check(std::abs(playback_.position()-snapshot_->positionFor(anchor+1))<.01,"logical reading position after insertion");
        log<<"METRIC incremental_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" reused="<<snapshot_->reusedBlocks<<"\n";log.flush();
        select(0,0);spin("spacing")->setValue(3);
        check(waitLayout()&&renderReady()&&fmtAt(0).fontLetterSpacing()==3&&fmtAt(editor_->document()->characterCount()-4).fontLetterSpacing()==3,"100k whole style change published");
        log<<"METRIC whole_style_worker_ms="<<layoutMs_<<" publish_ms="<<changeMs_<<" indexed_rows="<<snapshot_->compactRows<<" raw_rows="<<snapshot_->rawRows<<"\n";
        playback_.reset();
        check(renderReady()&&requireOutputPixels("100k before close"),"100k actual colored glyphs before output close");
        for(int i=0;i<5;++i){
            const auto session=outputSession_;
            output_->close();QCoreApplication::processEvents();
            button("output")->click();outSurface_->update();
            check(outputSession_==session+1,"output reopen creates fresh native window");
            check(renderReady()&&until([&]{return output_->isVisible()&&output_->isExposed()&&outSurface_->renderSerial()>0;}),"output reopen new exposed render");
            check(requireOutputPixels("reopened 100k"),"output close and reopen with matching actual glyph pixels");
        }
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
        speed_->setValue(10);play_->click();until([]{return false;},400);
        auto pm=previewMeter_->read(),om=outputMeter_->read();
        log<<"METRIC preview_callbacks="<<pm.samples<<" output_callbacks="<<om.samples<<" preview_fps="<<pm.fps<<" output_fps="<<om.fps<<"\n";
        check(pm.samples>0&&om.samples>0,"frame callback samples present");
        playback_.pause();output_->close();
        // Destructor cancels and joins in-flight worker; CI process exit is the final check.
        editor_->setPlainText(text+" FINAL");startLayout();
        log<<"INTEGRATION_PASS checks="<<checks<<"\n";log.flush();return 0;
    }catch(const std::exception &e){log<<"INTEGRATION_FAIL "<<e.what()<<"\n";log.flush();return 1;}
}

int main(int argc,char **argv){QApplication app(argc,argv);app.setApplicationName("StudioPrompterEngineLab");app.setApplicationVersion(QStringLiteral(PROMPTER_LAB_VERSION));app.setOrganizationName("StudioPrompterV2Lab");Lab lab;lab.show();
    const auto args=app.arguments();const int test=args.indexOf("--integration");
    if(test>=0){
        if(test+1>=args.size())return 2;
        QFile report(args[test+1]);if(!report.open(QIODevice::WriteOnly|QIODevice::Text|QIODevice::Truncate))return 2;
        QTextStream log(&report);
        QTimer::singleShot(0,&app,[&]{const int result=lab.integration(log);app.exit(result);});
        return app.exec(); // Keep report and stream alive until integration finishes.
    }else if(args.contains("--smoke"))QTimer::singleShot(500,&app,&QCoreApplication::quit);
    return app.exec();}
