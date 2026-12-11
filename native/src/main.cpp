#include "document.hpp"
#include "layout.hpp"
#include "playback.hpp"
#include "surface.hpp"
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
#include <memory>
#include <functional>
using namespace prompter;

class Lab final : public QWidget {
public:
    Lab(){
        setWindowTitle(QStringLiteral("Studio Prompter PRO 2.0 — ENGINE LAB (PHASE 03A)"));resize(1280,760);
        auto *main=new QVBoxLayout(this);auto *top=new QHBoxLayout;
        main->addWidget(new QLabel(QStringLiteral("핵심 엔진 검증용 · 실제 방송 사용 금지 · 저장 기능 미구현")));
        main->addLayout(top);
        auto *font=new QFontComboBox;top->addWidget(font);
        auto *size=new QSpinBox;size->setRange(12,160);size->setValue(45);top->addWidget(new QLabel(QStringLiteral("크기")));top->addWidget(size);
        auto *bold=new QCheckBox(QStringLiteral("굵게"));top->addWidget(bold);
        auto *color=new QPushButton(QStringLiteral("색상"));top->addWidget(color);
        auto *spacing=new QDoubleSpinBox;spacing->setRange(-10,40);spacing->setSingleStep(.5);top->addWidget(new QLabel(QStringLiteral("자간")));top->addWidget(spacing);
        auto *row=new QDoubleSpinBox;row->setRange(.5,5);row->setValue(1.5);row->setSingleStep(.1);top->addWidget(new QLabel(QStringLiteral("행간")));top->addWidget(row);
        auto *blank=new QDoubleSpinBox;blank->setRange(0,10);blank->setValue(.3);blank->setSingleStep(.1);top->addWidget(new QLabel(QStringLiteral("빈 줄")));top->addWidget(blank);
        auto *blankSelect=new QPushButton(QStringLiteral("현재 빈 줄 선택"));top->addWidget(blankSelect);
        auto *center=new QPushButton(QStringLiteral("중앙 정렬"));top->addWidget(center);
        auto *split=new QSplitter;main->addWidget(split,1);
        editor_=new QTextEdit;editor_->setAcceptRichText(false);
        QFont start=QApplication::font();start.setPixelSize(45);editor_->document()->setDefaultFont(start);
        editor_->setPlainText(QStringLiteral("안녕하세요. 여러분.\n오늘 방송을 시작하겠습니다.\n\n이 문장은 글자별 서식을 시험하는 문장입니다.\n\n여러분과 함께하는 시간을 소개합니다.\n한글과 English 123을 함께 확인합니다.\n마지막 문장입니다."));
        applyAlignment(*editor_->document(),QTextCursor(editor_->document()),Qt::AlignHCenter);
        split->addWidget(editor_);
        auto *view=new QQuickWindow;view->setColor(Qt::black);preview_=makeSurface(view);
        auto *container=QWidget::createWindowContainer(view);container->setMinimumWidth(300);split->addWidget(container);split->setSizes({600,600});
        auto *controls=new QHBoxLayout;main->addLayout(controls);
        play_=new QPushButton(QStringLiteral("재생"));controls->addWidget(play_);
        auto *zero=new QPushButton(QStringLiteral("처음"));controls->addWidget(zero);
        speed_=new QSpinBox;speed_->setRange(0,100);speed_->setValue(10);controls->addWidget(new QLabel(QStringLiteral("속도")));controls->addWidget(speed_);
        auto *minus=new QPushButton("−");auto *plus=new QPushButton("+");controls->addWidget(minus);controls->addWidget(plus);
        auto *lead=new QCheckBox(QStringLiteral("리드선"));lead->setChecked(true);controls->addWidget(lead);
        auto *enter=new QCheckBox(QStringLiteral("↵ Enter"));controls->addWidget(enter);
        auto *mirror=new QCheckBox(QStringLiteral("좌우반전"));controls->addWidget(mirror);
        auto *output=new QPushButton(QStringLiteral("송출 테스트창"));controls->addWidget(output);
        controls->addStretch();
        main->addWidget(new QLabel(QStringLiteral("조작 영역에서 Space 재생/정지 · ←/→ 속도 · Shift+← 누름 역재생 · Shift+↑/↓ 줄 이동")));
        timeline_=new QSlider(Qt::Horizontal);timeline_->setRange(0,10000);main->addWidget(timeline_);
        status_=new QLabel;main->addWidget(status_);
        // Editor cursor selection remains available when toolbar takes focus.
        auto fmt=[this](const QTextCharFormat &f){applyCharacter(*editor_->document(),editor_->textCursor(),f);};
        connect(font,&QFontComboBox::currentFontChanged,this,[fmt](const QFont &f){QTextCharFormat c;c.setFontFamilies({f.family()});fmt(c);});
        connect(size,qOverload<int>(&QSpinBox::valueChanged),this,[fmt](int v){QTextCharFormat c;c.setProperty(QTextFormat::FontPixelSize,v);fmt(c);});
        connect(bold,&QCheckBox::toggled,this,[fmt](bool v){QTextCharFormat c;c.setFontWeight(v?QFont::Bold:QFont::Normal);fmt(c);});
        connect(color,&QPushButton::clicked,this,[this,fmt]{auto c=QColorDialog::getColor(Qt::white,this);if(c.isValid()){QTextCharFormat f;f.setForeground(c);fmt(f);}});
        connect(spacing,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[fmt](double v){QTextCharFormat c;c.setFontLetterSpacingType(QFont::AbsoluteSpacing);c.setFontLetterSpacing(v);fmt(c);});
        connect(row,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double v){applyRowFactor(*editor_->document(),editor_->textCursor(),v);});
        connect(center,&QPushButton::clicked,this,[this]{applyAlignment(*editor_->document(),editor_->textCursor(),Qt::AlignHCenter);});
        connect(blankSelect,&QPushButton::clicked,this,[this]{auto b=editor_->textCursor().block();explicitBlank_=b.text().trimmed().isEmpty()?b.position():-1;status_->setText(explicitBlank_>=0?QStringLiteral("현재 빈 줄 선택"):QStringLiteral("빈 줄에 커서를 놓으세요."));});
        connect(blank,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double v){if(!applyBlankFactor(*editor_->document(),editor_->textCursor(),v,explicitBlank_))status_->setText(QStringLiteral("선택한 영역에 빈 줄 없음"));});
        connect(editor_,&QTextEdit::cursorPositionChanged,this,[this]{explicitBlank_=-1;});
        connect(editor_->document(),&QTextDocument::contentsChanged,this,[this]{layoutDirty_=true;});
        connect(editor_->document(),&QTextDocument::contentsChange,this,[this](int at,int removed,int added){if(!layoutDirty_&&snapshot_){pendingAnchor_=snapshot_->anchorAt(playback_.position());}if(pendingAnchor_>=0&&at<pendingAnchor_)pendingAnchor_=at+removed<=pendingAnchor_?pendingAnchor_+added-removed:at;layoutDirty_=true;});
        connect(play_,&QPushButton::clicked,this,[this]{playback_.toggle();refreshControls();setFocus();});
        connect(zero,&QPushButton::clicked,this,[this]{playback_.reset();refreshControls();setFocus();});
        connect(speed_,qOverload<int>(&QSpinBox::valueChanged),this,[this](int v){playback_.setSpeed(v);refreshControls();});
        connect(minus,&QPushButton::clicked,this,[this]{playback_.adjust(-2);refreshControls();setFocus();});
        connect(plus,&QPushButton::clicked,this,[this]{playback_.adjust(2);refreshControls();setFocus();});
        connect(lead,&QCheckBox::toggled,this,[this](bool v){lead_=v;options();});
        connect(enter,&QCheckBox::toggled,this,[this](bool v){enter_=v;options();});
        connect(mirror,&QCheckBox::toggled,this,[this](bool v){mirror_=v;options();});
        connect(output,&QPushButton::clicked,this,[this]{
            if(!output_){output_=std::make_unique<QQuickWindow>();output_->setTitle(QStringLiteral("송출 엔진 테스트 — 정식 송출 아님"));output_->setColor(Qt::black);outSurface_=makeSurface(output_.get());output_->resize(960,540);if(snapshot_)outSurface_->setSnapshot(snapshot_);}
            options();outSurface_->setPosition(playback_.position());output_->show();
        });
        connect(timeline_,&QSlider::sliderMoved,this,[this](int v){playback_.seek(playback_.end()*v/10000.0);});
        setFocusPolicy(Qt::StrongFocus);qApp->installEventFilter(this);
        connect(qApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState s){if(s!=Qt::ApplicationActive){playback_.releaseReverse();refreshControls();}});
        rebuild();clock_.start();timer_.setTimerType(Qt::PreciseTimer);timer_.setInterval(8);
        connect(&timer_,&QTimer::timeout,this,[this]{tick();});timer_.start();
    }
    ~Lab() override{qApp->removeEventFilter(this);timer_.stop();}
protected:
    bool eventFilter(QObject *obj,QEvent *event) override{
        if(event->type()==QEvent::WindowDeactivate){playback_.releaseReverse();refreshControls();}
        if(event->type()!=QEvent::KeyPress&&event->type()!=QEvent::KeyRelease)return QWidget::eventFilter(obj,event);
        auto *e=static_cast<QKeyEvent*>(event);
        if(event->type()==QEvent::KeyRelease){if(e->key()==Qt::Key_Left||e->key()==Qt::Key_Shift){playback_.releaseReverse();refreshControls();}return false;}
        QWidget *f=QApplication::focusWidget();
        if(f&&(qobject_cast<QTextEdit*>(f)||qobject_cast<QLineEdit*>(f)||qobject_cast<QAbstractSpinBox*>(f)||qobject_cast<QComboBox*>(f)||editor_->isAncestorOf(f)))return false;
        if(QApplication::activeModalWidget())return false;
        if(e->modifiers()==Qt::ShiftModifier && e->key()==Qt::Key_Left){if(!e->isAutoRepeat())playback_.beginReverse(2);refreshControls();return true;}
        if(e->modifiers()==Qt::ShiftModifier&&(e->key()==Qt::Key_Up||e->key()==Qt::Key_Down)){if(snapshot_)playback_.seek(snapshot_->step(playback_.position(),e->key()==Qt::Key_Up?-1:1));return true;}
        if(e->modifiers()!=Qt::NoModifier)return false;
        if(e->key()==Qt::Key_Space&&!e->isAutoRepeat()){playback_.toggle();refreshControls();return true;}
        if(e->key()==Qt::Key_Left||e->key()==Qt::Key_Right){playback_.adjust(e->key()==Qt::Key_Left?-2:2);refreshControls();return true;}
        return false;
    }
private:
    Surface *makeSurface(QQuickWindow *w){
        auto *s=new Surface(w->contentItem());auto resize=[s,w]{s->setSize(QSizeF(w->width(),w->height()));};
        connect(w,&QQuickWindow::widthChanged,s,resize);connect(w,&QQuickWindow::heightChanged,s,resize);resize();return s;
    }
    void options(){preview_->setOptions(enter_,lead_);if(outSurface_)outSurface_->setOptions(false,lead_,mirror_);}
    void refreshControls(){const QSignalBlocker b(speed_);speed_->setValue(int(playback_.speed()));play_->setText(playback_.mode()==Playback::Mode::Paused?QStringLiteral("재생"):QStringLiteral("정지"));}
    void rebuild(){
        int anchor=pendingAnchor_>=0?pendingAnchor_:snapshot_?snapshot_->anchorAt(playback_.position()):0;
        double within=snapshot_?playback_.position()-snapshot_->positionFor(snapshot_->anchorAt(playback_.position())):0;
        try{auto next=buildLayout(*editor_->document(),++generation_);snapshot_=std::move(next);playback_.setEnd(snapshot_->end);playback_.seek(snapshot_->positionFor(anchor)+within);preview_->setSnapshot(snapshot_);if(outSurface_)outSurface_->setSnapshot(snapshot_);layoutError_.clear();}
        catch(const std::exception &e){layoutError_=QString::fromUtf8(e.what());}
        layoutDirty_=false;pendingAnchor_=-1;options();
    }
    void tick(){
        const double dt=clock_.nsecsElapsed()/1e9;clock_.restart();playback_.advance(dt);
        if(layoutDirty_)rebuild();
        preview_->setPosition(playback_.position());if(outSurface_)outSurface_->setPosition(playback_.position());
        refreshControls();{QSignalBlocker b(timeline_);if(!timeline_->isSliderDown())timeline_->setValue(playback_.end()>0?int(10000*playback_.position()/playback_.end()):0);}
        if(!layoutError_.isEmpty())status_->setText(QStringLiteral("레이아웃 오류: ")+layoutError_);
        else status_->setText(QStringLiteral("레이아웃 %1 · 위치 %2/%3 · tick %4 ms (FPS 아님)").arg(generation_).arg(playback_.position(),0,'f',1).arg(playback_.end(),0,'f',1).arg(dt*1000,0,'f',1));
    }
    QTextEdit *editor_=nullptr;Surface *preview_=nullptr,*outSurface_=nullptr;QPushButton *play_=nullptr;QSpinBox *speed_=nullptr;QSlider *timeline_=nullptr;QLabel *status_=nullptr;
    std::unique_ptr<QQuickWindow> output_;SnapshotPtr snapshot_;Playback playback_;QElapsedTimer clock_;QTimer timer_;
    quint64 generation_=0;bool layoutDirty_=true,lead_=true,enter_=false,mirror_=false;int explicitBlank_=-1,pendingAnchor_=-1;QString layoutError_;
};
int main(int argc,char **argv){QApplication app(argc,argv);app.setApplicationName("StudioPrompterEngineLab");app.setOrganizationName("StudioPrompterV2Lab");Lab lab;lab.show();if(app.arguments().contains("--smoke"))QTimer::singleShot(500,&app,&QCoreApplication::quit);return app.exec();}
