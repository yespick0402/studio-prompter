#include "document.hpp"
#include <QTextBlock>
#include <QVariant>
#include <QTextFrame>
#include <QColor>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace prompter {
namespace {
// Use Qt's own native undo stack, so document-wide defaults and fragment
// changes travel together through keyboard, toolbar and context-menu undo.
// The document owns each undo item; these items never edit its text.
constexpr char GlobalBrushKey[]="prompterGlobalBrushes";
constexpr char GlobalRowKey[]="prompterGlobalRow";
constexpr char GlobalAlignKey[]="prompterGlobalAlignment";
bool wholeSelection(const QTextDocument &doc,const QTextCursor &cursor){
    return !cursor.hasSelection()||(cursor.selectionStart()==0&&cursor.selectionEnd()==doc.characterCount()-1);
}
class GlobalChoiceUndo final : public QAbstractUndoItem {
public:
    GlobalChoiceUndo(QTextDocument &doc,const char *key,QVariant before,QVariant after):doc_(doc),key_(key),before_(std::move(before)),after_(std::move(after)){}
    void undo() override{doc_.setProperty(key_,before_);}
    void redo() override{doc_.setProperty(key_,after_);}
private:
    QTextDocument &doc_;const char *key_;QVariant before_,after_;
};
void changeChoice(QTextDocument &doc,const char *key,const QVariant &after){
    const auto before=doc.property(key);
    if(before==after)return;
    doc.setProperty(key,after);
    if(doc.isUndoRedoEnabled())doc.appendUndoItem(new GlobalChoiceUndo(doc,key,before,after));
}
struct WholeFormatDefaults {
    QFont font;
    QTextCharFormat firstBlock;
    QVariant brushes;
};
WholeFormatDefaults wholeDefaults(const QTextDocument &doc){
    return {doc.defaultFont(),doc.begin().charFormat(),doc.property(GlobalBrushKey)};
}
bool sameDefaults(const WholeFormatDefaults &a,const WholeFormatDefaults &b){
    return a.font==b.font&&a.font.resolveMask()==b.font.resolveMask()&&a.firstBlock==b.firstBlock&&a.brushes==b.brushes;
}
class WholeFormatUndo final : public QAbstractUndoItem {
public:
    WholeFormatUndo(QTextDocument &doc,WholeFormatDefaults before,WholeFormatDefaults after)
        : doc_(doc),before_(std::move(before)),after_(std::move(after)){}
    void undo() override {restore(before_);}
    void redo() override {restore(after_);}
private:
    void restore(const WholeFormatDefaults &state){
        // Qt stores the initial paragraph's character format separately
        // (position -1). Unlike normal fragments, it has no ordinary
        // CharFormatChanged undo record. Restore it explicitly. Qt invokes
        // custom items with native recording disabled inside an edit block.
        if(doc_.defaultFont()!=state.font||doc_.defaultFont().resolveMask()!=state.font.resolveMask())
            doc_.setDefaultFont(state.font);
        doc_.setProperty(GlobalBrushKey,state.brushes);
        if(doc_.begin().charFormat()!=state.firstBlock)
            QTextCursor(doc_.begin()).setBlockCharFormat(state.firstBlock);
    }
    QTextDocument &doc_; WholeFormatDefaults before_,after_;
};
constexpr char GlobalBlankKey[]="prompterGlobalBlankFactor";
class BlankFactorUndo final : public QAbstractUndoItem {
public:
    BlankFactorUndo(QTextDocument &doc,QVariant before,QVariant after)
        : doc_(doc),before_(std::move(before)),after_(std::move(after)){}
    void undo() override {doc_.setProperty(GlobalBlankKey,before_);}
    void redo() override {doc_.setProperty(GlobalBlankKey,after_);}
private:
    QTextDocument &doc_; QVariant before_,after_;
};
}
QTextCharFormat globalBrushFormat(const QTextDocument &doc){
    return doc.property(GlobalBrushKey).value<QTextFormat>().toCharFormat();
}
double globalRowFactor(const QTextDocument &doc){
    bool ok=false;const double v=doc.property(GlobalRowKey).toDouble(&ok);
    return ok&&std::isfinite(v)?v:DefaultRowFactor;
}
Qt::Alignment globalAlignment(const QTextDocument &doc){
    const auto v=doc.property(GlobalAlignKey);return v.isValid()?Qt::Alignment(v.toInt()):Qt::AlignLeft;
}
void initializeGlobalChoices(QTextDocument &doc,const QTextCharFormat &brushes,double row,Qt::Alignment align){
    doc.setProperty(GlobalBrushKey,QVariant::fromValue(QTextFormat(brushes)));
    doc.setProperty(GlobalRowKey,row);doc.setProperty(GlobalAlignKey,int(align));
}
static void eachBlock(QTextDocument &doc,const QTextCursor &cursor,const std::function<void(QTextBlock)> &fn) {
    const int lo=cursor.hasSelection()?cursor.selectionStart():0;
    const int hi=cursor.hasSelection()?cursor.selectionEnd():doc.characterCount();
    const bool all=!cursor.hasSelection() || (lo==0 && hi==doc.characterCount()-1);
    for(QTextBlock b=doc.findBlock(lo);b.isValid();b=b.next()){
        if(!all && b.position()>=hi) break;
        fn(b);
    }
}
void applyCharacter(QTextDocument &doc,QTextCursor cursor,const QTextCharFormat &patch){
    const bool all=!cursor.hasSelection() || (cursor.selectionStart()==0 && cursor.selectionEnd()==doc.characterCount()-1);
    // Snapshot only the two values outside Qt's ordinary fragment history.
    // Capture before any mutation, including initial paragraph merges.
    const auto before=all?wholeDefaults(doc):WholeFormatDefaults{};
    if(all) cursor.select(QTextCursor::Document);
    cursor.beginEditBlock();
    cursor.mergeCharFormat(patch);
    if(all) {
        QTextCharFormat defaults;
        defaults.setFont(before.font);
        defaults.merge(patch);
        const auto font=defaults.font();
        if(before.font!=font||before.font.resolveMask()!=font.resolveMask())doc.setDefaultFont(font);
        // Preserve formatting of empty paragraphs and newly typed text.
        for(auto b=doc.begin();b.isValid();b=b.next()){
            QTextCursor bc(b); bc.mergeBlockCharFormat(patch);
        }
        if(patch.hasProperty(QTextFormat::ForegroundBrush)||patch.hasProperty(QTextFormat::BackgroundBrush)){
            auto brushes=globalBrushFormat(doc);
            if(patch.hasProperty(QTextFormat::ForegroundBrush))brushes.setForeground(patch.foreground());
            if(patch.hasProperty(QTextFormat::BackgroundBrush))brushes.setBackground(patch.background());
            doc.setProperty(GlobalBrushKey,QVariant::fromValue(QTextFormat(brushes)));
        }
        const auto after=wholeDefaults(doc);
        // Append last: undo restores these special values before native
        // fragments, redo restores them after native fragments.
        if(doc.isUndoRedoEnabled()&&!sameDefaults(before,after))
            doc.appendUndoItem(new WholeFormatUndo(doc,before,after));
    }
    cursor.endEditBlock();
}
void applyRowFactor(QTextDocument &doc,QTextCursor cursor,double value){
    if(!std::isfinite(value))return;
    value=std::clamp(value,0.5,5.0);
    cursor.beginEditBlock();
    eachBlock(doc,cursor,[&](QTextBlock b){ QTextBlockFormat f; f.setProperty(RowFactor,value);f.setLineHeight(value*100,QTextBlockFormat::ProportionalHeight);QTextCursor(b).mergeBlockFormat(f); });
    if(wholeSelection(doc,cursor)&&globalRowFactor(doc)!=value)changeChoice(doc,GlobalRowKey,value);
    cursor.endEditBlock();
}
void applyAlignment(QTextDocument &doc,QTextCursor cursor,Qt::Alignment value){
    cursor.beginEditBlock();
    eachBlock(doc,cursor,[&](QTextBlock b){QTextBlockFormat f;f.setAlignment(value);QTextCursor(b).mergeBlockFormat(f);});
    if(wholeSelection(doc,cursor)&&globalAlignment(doc)!=value)changeChoice(doc,GlobalAlignKey,int(value));
    cursor.endEditBlock();
}
double blankFactor(const QTextDocument &doc){
    bool ok=false;const double v=doc.property(GlobalBlankKey).toDouble(&ok);
    return ok&&std::isfinite(v)?std::clamp(v,0.0,10.0):DefaultBlankFactor;
}
bool setBlankFactor(QTextDocument &doc,double value){
    if(!std::isfinite(value))return false;
    value=std::clamp(value,0.0,10.0);
    if(value==blankFactor(doc))return false;
    // Preserve the document-wide property across paragraphs/setPlainText.
    // The native edit block emits contentsChanged for apply/undo/redo,
    // allowing the existing layout revision path to run without text edits.
    const auto before=doc.property(GlobalBlankKey);const QVariant after(value);
    QTextCursor cursor(&doc);cursor.beginEditBlock();
    doc.setProperty(GlobalBlankKey,after);
    if(doc.isUndoRedoEnabled())doc.appendUndoItem(new BlankFactorUndo(doc,before,after));
    cursor.endEditBlock();
    return true;
}
bool applyStagedFormatting(QTextDocument &doc,const QTextDocument &staged){
    if(&doc==&staged)return true;
    if(doc.characterCount()!=staged.characterCount()||doc.blockCount()!=staged.blockCount()||
       doc.toRawText()!=staged.toRawText()||!doc.rootFrame()->childFrames().isEmpty()||
       !staged.rootFrame()->childFrames().isEmpty())return false;
    // Preflight all coordinates before any mutation.
    auto live=doc.begin();
    for(auto b=staged.begin();b.isValid();b=b.next(),live=live.next()){
        if(!live.isValid()||live.position()!=b.position()||live.length()!=b.length())return false;
        for(auto it=b.begin();!it.atEnd();++it){
            const auto fragment=it.fragment();
            if(fragment.isValid()&&(fragment.position()<b.position()||
                fragment.position()+fragment.length()>b.position()+b.length()-1))return false;
        }
    }
    if(live.isValid())return false;
    const auto before=wholeDefaults(doc);
    QTextCursor transaction(&doc);transaction.beginEditBlock();
    if(doc.defaultFont()!=staged.defaultFont()||doc.defaultFont().resolveMask()!=staged.defaultFont().resolveMask())
        doc.setDefaultFont(staged.defaultFont());
    for(auto b=staged.begin();b.isValid();b=b.next()){
        for(auto it=b.begin();!it.atEnd();++it){
            const auto fragment=it.fragment();if(!fragment.isValid())continue;
            QTextCursor range(&doc);range.setPosition(fragment.position());
            range.setPosition(fragment.position()+fragment.length(),QTextCursor::KeepAnchor);
            range.setCharFormat(fragment.charFormat());
        }
        QTextCursor paragraph(doc.findBlock(b.position()));
        paragraph.setBlockFormat(b.blockFormat());
        paragraph.setBlockCharFormat(b.charFormat());
    }
    doc.setProperty(GlobalBrushKey,QVariant::fromValue(QTextFormat(globalBrushFormat(staged))));
    changeChoice(doc,GlobalRowKey,globalRowFactor(staged));
    changeChoice(doc,GlobalAlignKey,int(globalAlignment(staged)));
    setBlankFactor(doc,blankFactor(staged));
    const auto after=wholeDefaults(doc);
    // The first block's initial format and default font require the same
    // special undo item as whole-document formatting.
    if(doc.isUndoRedoEnabled()&&!sameDefaults(before,after))
        doc.appendUndoItem(new WholeFormatUndo(doc,before,after));
    transaction.endEditBlock();
    return true;
}
double rowFactor(const QTextBlock &b){auto f=b.blockFormat();return f.hasProperty(RowFactor)?f.doubleProperty(RowFactor):DefaultRowFactor;}
namespace {
class ClipboardDocument final : public QTextDocument {
protected:
    QVariant loadResource(int,const QUrl &) override {return {};}
};
QString normalizePaste(QString text){
    text.replace(QStringLiteral("\r\n"),QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'),QLatin1Char('\n'));
    text.replace(QChar(QChar::ParagraphSeparator),QLatin1Char('\n'));
    text.replace(QChar(QChar::LineSeparator),QLatin1Char('\n'));
    return text;
}
bool supportedPasteText(const QString &text){
    if(text.contains(QChar(QChar::ObjectReplacementCharacter))||text.contains(QChar(u'\0')))return false;
    return !text.isEmpty()&&text.size()<=1000000;
}
QTextCharFormat supportedPasteFormat(const QTextCharFormat &source,const QTextCharFormat &base){
    QTextCharFormat out=base;
    // Copy supported character properties only, not links, objects,
    // arbitrary CSS, vertical alignment, or paragraph layout.
    if(source.hasProperty(QTextFormat::FontFamilies))out.setProperty(QTextFormat::FontFamilies,source.property(QTextFormat::FontFamilies));
    if(source.hasProperty(QTextFormat::FontWeight))out.setFontWeight(std::clamp(source.fontWeight(),100,900));
    if(source.hasProperty(QTextFormat::FontItalic))out.setFontItalic(source.fontItalic());
    if(source.hasProperty(QTextFormat::FontUnderline)||source.hasProperty(QTextFormat::TextUnderlineStyle))out.setFontUnderline(source.fontUnderline());
    if(source.hasProperty(QTextFormat::FontStrikeOut))out.setFontStrikeOut(source.fontStrikeOut());
    double pixels=source.doubleProperty(QTextFormat::FontPixelSize);
    if(!(pixels>0)&&source.fontPointSize()>0)pixels=source.fontPointSize()*96.0/72.0;
    if(std::isfinite(pixels)&&pixels>0)out.setProperty(QTextFormat::FontPixelSize,int(std::lround(std::clamp(pixels,12.0,160.0))));
    if(source.hasProperty(QTextFormat::FontLetterSpacing)&&source.fontLetterSpacingType()==QFont::AbsoluteSpacing&&std::isfinite(source.fontLetterSpacing())){
        out.setFontLetterSpacingType(QFont::AbsoluteSpacing);out.setFontLetterSpacing(std::clamp(source.fontLetterSpacing(),-10.0,40.0));
    }
    if(source.hasProperty(QTextFormat::ForegroundBrush)&&(source.foreground().style()==Qt::SolidPattern||source.foreground().style()==Qt::NoBrush))out.setForeground(source.foreground());
    if(source.hasProperty(QTextFormat::BackgroundBrush)&&(source.background().style()==Qt::SolidPattern||source.background().style()==Qt::NoBrush))out.setBackground(source.background());
    return out;
}
struct PasteRun {QString text;QTextCharFormat format;};
}
PasteResult pasteScript(QTextCursor &cursor,const QMimeData &source,bool keepFormatting){
    if(cursor.isNull()||!cursor.document()||!source.hasText())return PasteResult::Rejected;
    const auto plain=normalizePaste(source.text());
    const qint64 resultLength=qint64(cursor.document()->characterCount()-1)-(cursor.selectionEnd()-cursor.selectionStart())+plain.size();
    if(!supportedPasteText(plain)||resultLength>1000000)return PasteResult::Rejected;
    auto first=cursor;
    if(cursor.hasSelection()){
        first.setPosition(cursor.selectionStart());first.setPosition(cursor.selectionStart()+1,QTextCursor::KeepAnchor);
    }
    const auto base=first.charFormat();
    QVector<PasteRun> runs;
    bool rich=false;
    if(keepFormatting&&source.hasHtml()){
        const auto html=source.html();
        if(!html.isEmpty()&&html.size()<=2000000){
            ClipboardDocument parsed;parsed.setUndoRedoEnabled(false);parsed.setHtml(html);
            // The original plain clipboard text is authoritative. Do not
            // silently lose list/table/object text through a rich conversion.
            if(parsed.rootFrame()->childFrames().isEmpty()&&parsed.characterCount()<=1000001&&normalizePaste(parsed.toRawText())==plain){
                QString reconstructed;reconstructed.reserve(plain.size());bool valid=true;
                for(auto b=parsed.begin();b.isValid()&&valid;b=b.next()){
                    if(b.textList()){valid=false;break;}
                    for(auto it=b.begin();!it.atEnd();++it){
                        const auto fragment=it.fragment();if(!fragment.isValid())continue;
                        if(fragment.charFormat().objectType()!=QTextFormat::NoObject||runs.size()>=10000){valid=false;break;}
                        auto text=normalizePaste(fragment.text());reconstructed+=text;
                        runs.append(PasteRun{std::move(text),supportedPasteFormat(fragment.charFormat(),base)});
                    }
                    if(b.next().isValid()){if(runs.size()>=10000){valid=false;break;}reconstructed+=QLatin1Char('\n');runs.append(PasteRun{QStringLiteral("\n"),base});}
                }
                rich=valid&&reconstructed==plain;
            }
        }
    }
    // One undo command, even with many formatted runs. Retain destination
    // paragraph alignment/spacing and do not import external block properties.
    cursor.beginEditBlock();
    if(cursor.hasSelection())cursor.removeSelectedText();
    const auto paragraph=cursor.blockFormat();
    auto insert=[&](const QString &text,const QTextCharFormat &format){
        qsizetype from=0;
        for(;;){
            const auto newline=text.indexOf(QLatin1Char('\n'),from);
            if(newline<0){if(from<text.size())cursor.insertText(text.mid(from),format);break;}
            if(newline>from)cursor.insertText(text.mid(from,newline-from),format);
            cursor.insertBlock(paragraph,format);from=newline+1;
        }
    };
    if(rich){for(const auto &run:runs)insert(run.text,run.format);}
    else insert(plain,base);
    cursor.endEditBlock();
    return rich?PasteResult::Rich:(keepFormatting&&source.hasHtml()?PasteResult::PlainFallback:PasteResult::Plain);
}
QString decodeSearchField(const QString &value){
    QString out;out.reserve(value.size());
    for(qsizetype i=0;i<value.size();++i){
        if(value[i]==QLatin1Char('\\')&&i+1<value.size()){
            if(value[i+1]==QLatin1Char('n')){out+=QLatin1Char('\n');++i;continue;}
            if(value[i+1]==QLatin1Char('\\')){out+=QLatin1Char('\\');++i;continue;}
        }
        out+=value[i];
    }
    return out;
}
QVector<LiteralMatch> findLiteralMatches(const QTextDocument &doc,const QString &needle,Qt::CaseSensitivity sensitivity,bool ignoreLineBreaks){
    QVector<LiteralMatch> matches;
    if(needle.isEmpty()||needle.size()>1000000||doc.characterCount()>1000001)return matches;
    QString raw=doc.toRawText();
    raw.replace(QChar(QChar::ParagraphSeparator),QLatin1Char('\n'));
    raw.replace(QChar(QChar::LineSeparator),QLatin1Char('\n'));
    // Explicit newline queries retain exact matching, even with the
    // default ignore option enabled. No whitespace other than LF is removed.
    const bool bridge=ignoreLineBreaks&&!needle.contains(QLatin1Char('\n'))&&raw.contains(QLatin1Char('\n'));
    QVector<int> original;
    QString searchable;
    if(bridge){
        searchable.reserve(raw.size());original.reserve(raw.size());
        for(qsizetype i=0;i<raw.size();++i){
            if(raw[i]==QLatin1Char('\n'))continue;
            searchable+=raw[i];original.append(int(i));
        }
    }else searchable=std::move(raw);
    for(qsizetype at=0;;){
        const auto found=searchable.indexOf(needle,at,sensitivity);
        if(found<0)break;
        const int start=bridge?original[found]:int(found);
        const int end=bridge?original[found+needle.size()-1]+1:int(found+needle.size());
        matches.append(LiteralMatch{start,end-start});at=found+needle.size();
    }
    return matches;
}
int replaceLiteralMatches(QTextDocument &doc,const QString &needle,const QString &replacement,Qt::CaseSensitivity sensitivity,int onlyStart,bool ignoreLineBreaks){
    if(doc.characterCount()>1000001||replacement.size()>1000000)return -1;
    auto matches=findLiteralMatches(doc,needle,sensitivity,ignoreLineBreaks);
    if(onlyStart>=0){
        const auto it=std::lower_bound(matches.cbegin(),matches.cend(),onlyStart,[](const LiteralMatch &a,int pos){return a.start<pos;});
        if(it==matches.cend()||it->start!=onlyStart)return 0;
        const auto selected=*it;matches={selected};
    }
    if(matches.isEmpty())return 0;
    // Avoid an unbounded synchronous GUI edit or expansion. All-or-nothing.
    // A search may bridge one or more line breaks. Never silently remove
    // them on replace: explicit newline syntax is required for such edits.
    qint64 newLength=doc.characterCount()-1;
    for(const auto &match:matches){
        if(match.length!=needle.size())return -2;
        newLength+=qint64(replacement.size())-match.length;
    }
    if(matches.size()>10000||newLength>1000000||newLength<0)return -1;
    QTextCursor cursor(&doc);cursor.beginEditBlock();
    // Work backwards so every original match offset stays valid.
    for(auto it=matches.crbegin();it!=matches.crend();++it){
        cursor.setPosition(it->start);
        cursor.setPosition(it->start+1,QTextCursor::KeepAnchor);
        const auto firstFormat=cursor.charFormat();
        cursor.setPosition(it->start);cursor.setPosition(it->start+it->length,QTextCursor::KeepAnchor);
        if(replacement.isEmpty())cursor.removeSelectedText();
        else cursor.insertText(replacement,firstFormat);
    }
    cursor.endEditBlock();
    return int(matches.size());
}
}
