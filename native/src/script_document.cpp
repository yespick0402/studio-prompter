#include "script_document.hpp"
#include "document.hpp"
#include <QTextBlock>
#include <QTextFrame>
#include <QJsonArray>
#include <QSet>
#include <QBrush>
#include <cmath>
#include <algorithm>
#include <utility>

namespace prompter::txt {
namespace {
CaptureResult capError(const QString &s){CaptureResult r;r.diagnostic=s;return r;}
StagedDocument stageError(const QString &s){StagedDocument r;r.diagnostic=s;return r;}
QJsonValue brushValue(const QBrush &b){
    if(b.style()==Qt::NoBrush)return QJsonValue(QJsonValue::Null);
    if(b.style()!=Qt::SolidPattern||!b.color().isValid())return QJsonValue(QJsonValue::Undefined);
    return b.color().name(QColor::HexArgb).toUpper();
}
QBrush brush(const QJsonValue &v){return v.isNull()?QBrush(Qt::NoBrush):QBrush(QColor(v.toString()));}
QString alignValue(Qt::Alignment a){
    if(a==Qt::AlignLeft)return QStringLiteral("left");
    if(a==Qt::AlignHCenter)return QStringLiteral("center");
    if(a==Qt::AlignRight)return QStringLiteral("right");
    return {};
}
Qt::Alignment alignment(const QJsonValue &v){
    const auto a=v.toString();return a=="center"?Qt::AlignHCenter:a=="right"?Qt::AlignRight:Qt::AlignLeft;
}
QJsonArray families(const QStringList &list){
    QJsonArray a;for(const auto &s:list)a.append(s);return a;
}
QStringList familyList(const QJsonValue &v){
    QStringList out;for(auto x:v.toArray())out.append(x.toString());return out;
}
QJsonObject fontValue(const QFont &f){
    auto names=f.families();if(names.isEmpty()&&!f.family().isEmpty())names.append(f.family());
    QJsonObject o{{"fontFamilies",families(names)},{"weight",int(f.weight())},{"italic",f.italic()},{"underline",f.underline()},{"strike",f.strikeOut()},
        {"spacingType",f.letterSpacingType()==QFont::AbsoluteSpacing?"absolute":"percentage"},{"spacing",f.letterSpacing()}};
    if(f.pixelSize()>0){o.insert("fontSize",f.pixelSize());o.insert("sizeUnit","px");}
    else{o.insert("fontSize",f.pointSizeF());o.insert("sizeUnit","pt");}
    return o;
}
QFont makeFont(const QJsonObject &o){
    QFont f;f.setFamilies(familyList(o.value("fontFamilies")));
    if(o.value("sizeUnit")=="px")f.setPixelSize(o.value("fontSize").toInt());else f.setPointSizeF(o.value("fontSize").toDouble());
    f.setWeight(static_cast<QFont::Weight>(o.value("weight").toInt()));
    f.setItalic(o.value("italic").toBool());f.setUnderline(o.value("underline").toBool());f.setStrikeOut(o.value("strike").toBool());
    f.setLetterSpacing(o.value("spacingType")=="absolute"?QFont::AbsoluteSpacing:QFont::PercentageSpacing,o.value("spacing").toDouble());
    return f;
}
bool charValue(const QTextCharFormat &f,const QJsonObject &base,const QFont &defaultFont,QJsonObject &out){
    if(f.objectType()!=QTextFormat::NoObject)return false;
    static const QSet<int> allowed{QTextFormat::FontFamilies,QTextFormat::FontFamily,QTextFormat::FontPixelSize,QTextFormat::FontPointSize,
        QTextFormat::FontWeight,QTextFormat::FontItalic,QTextFormat::FontUnderline,QTextFormat::TextUnderlineStyle,QTextFormat::FontStrikeOut,
        QTextFormat::FontLetterSpacing,QTextFormat::FontLetterSpacingType,QTextFormat::ForegroundBrush,QTextFormat::BackgroundBrush};
    const auto properties=f.properties();
    for(auto i=properties.cbegin();i!=properties.cend();++i)if(!allowed.contains(i.key()))return false;
    if(f.hasProperty(QTextFormat::FontFamilies)||f.hasProperty(QTextFormat::FontFamily)){
        auto list=f.font().families();if(list.isEmpty()&&!f.font().family().isEmpty())list.append(f.font().family());
        out.insert("fontFamilies",families(list));
    }
    if(f.hasProperty(QTextFormat::FontPixelSize)&&f.hasProperty(QTextFormat::FontPointSize))return false;
    if(f.hasProperty(QTextFormat::FontPixelSize)){out.insert("fontSize",f.intProperty(QTextFormat::FontPixelSize));out.insert("sizeUnit","px");}
    if(f.hasProperty(QTextFormat::FontPointSize)){out.insert("fontSize",f.fontPointSize());out.insert("sizeUnit","pt");}
    if(f.hasProperty(QTextFormat::FontWeight))out.insert("weight",f.fontWeight());
    if(f.hasProperty(QTextFormat::FontItalic))out.insert("italic",f.fontItalic());
    if(f.hasProperty(QTextFormat::FontStrikeOut))out.insert("strike",f.fontStrikeOut());
    if(f.hasProperty(QTextFormat::TextUnderlineStyle)&&f.underlineStyle()!=QTextCharFormat::NoUnderline&&f.underlineStyle()!=QTextCharFormat::SingleUnderline)return false;
    if(f.hasProperty(QTextFormat::FontUnderline)||f.hasProperty(QTextFormat::TextUnderlineStyle))out.insert("underline",f.fontUnderline());
    if(f.hasProperty(QTextFormat::FontLetterSpacing)||f.hasProperty(QTextFormat::FontLetterSpacingType)){
        const auto resolved=f.font().resolve(defaultFont);
        out.insert("spacingType",resolved.letterSpacingType()==QFont::AbsoluteSpacing?"absolute":"percentage");
        out.insert("spacing",resolved.letterSpacing());
    }
    for(const auto &entry:{std::pair<const char *,int>{"foreground",QTextFormat::ForegroundBrush},{"highlight",QTextFormat::BackgroundBrush}}){
        const auto b=entry.second==QTextFormat::ForegroundBrush?f.foreground():f.background();
        auto v=brushValue(b);if(v.isUndefined())return false;
        // Canonical sparse brushes: an explicit same-as-global brush has
        // identical supported semantics to the inherited one after restore.
        // Missing/NoBrush against a solid global is an explicit override.
        if(v!=base.value(entry.first))out.insert(entry.first,v);
    }
    return true;
}
QTextCharFormat makeChar(const QJsonObject &o,const QJsonObject &base){
    QTextCharFormat f;
    if(o.contains("fontFamilies"))f.setFontFamilies(familyList(o.value("fontFamilies")));
    if(o.contains("fontSize")){
        if(o.value("sizeUnit")=="px")f.setProperty(QTextFormat::FontPixelSize,o.value("fontSize").toInt());else f.setFontPointSize(o.value("fontSize").toDouble());
    }
    if(o.contains("weight"))f.setFontWeight(o.value("weight").toInt());
    if(o.contains("italic"))f.setFontItalic(o.value("italic").toBool());
    if(o.contains("underline"))f.setFontUnderline(o.value("underline").toBool());
    if(o.contains("strike"))f.setFontStrikeOut(o.value("strike").toBool());
    if(o.contains("spacing")){
        f.setFontLetterSpacingType(o.value("spacingType")=="absolute"?QFont::AbsoluteSpacing:QFont::PercentageSpacing);
        f.setFontLetterSpacing(o.value("spacing").toDouble());
    }
    if(o.contains("foreground"))f.setForeground(brush(o.value("foreground")));
    else if(!base.value("foreground").isNull())f.setForeground(brush(base.value("foreground")));
    if(o.contains("highlight"))f.setBackground(brush(o.value("highlight")));
    else if(!base.value("highlight").isNull())f.setBackground(brush(base.value("highlight")));
    return f;
}
QTextBlockFormat makeBlock(const QJsonObject &o,const QJsonObject &base){
    QTextBlockFormat f;
    const double row=(o.contains("rowFactor")?o.value("rowFactor"):base.value("rowFactor")).toDouble();
    f.setProperty(RowFactor,row);f.setLineHeight(row*100,QTextBlockFormat::ProportionalHeight);
    f.setAlignment(alignment(o.contains("alignment")?o.value("alignment"):base.value("alignment")));
    return f;
}
bool blockSupported(const QTextBlock &b){
    if(b.textList())return false;
    const auto f=b.blockFormat();
    static const QSet<int> allowed{QTextFormat::BlockAlignment,QTextFormat::LineHeight,QTextFormat::LineHeightType,RowFactor};
    const auto p=f.properties();
    for(auto i=p.cbegin();i!=p.cend();++i)if(!allowed.contains(i.key()))return false;
    if(f.hasProperty(QTextFormat::LineHeight)&&(f.lineHeightType()!=QTextBlockFormat::ProportionalHeight||std::abs(f.lineHeight()-rowFactor(b)*100)>1e-7))return false;
    return true;
}
}
DocumentBaseline liveBaseline(const QTextDocument &doc,const QColor &background){
    auto s=defaultSettings();auto f=fontValue(doc.defaultFont());
    const auto brushes=globalBrushFormat(doc);
    const auto fg=brushValue(brushes.foreground()),bg=brushValue(brushes.background());
    // Inserting Undefined removes the key; schema validation then refuses
    // an unsupported global brush instead of silently using synthetic defaults.
    f.insert("foreground",fg);f.insert("highlight",bg);
    s.insert("defaultStyle",f);s.insert("rowFactor",globalRowFactor(doc));s.insert("alignment",alignValue(globalAlignment(doc)));
    s.insert("blankFactor",blankFactor(doc));s.insert("background",background.name(QColor::HexArgb).toUpper());
    return {s};
}
DocumentBaseline liveBaseline(const QTextDocument &doc,const QColor &background,const output::Geometry &geometry){
    auto baseline=liveBaseline(doc,background);
    baseline.settings.insert("output",geometry.json());
    return baseline;
}
CaptureResult captureDocumentValue(const QTextDocument &doc,const DocumentBaseline &baseline,const QColor &background){
    if(doc.characterCount()>MaxTextUnits+1||!doc.rootFrame()->childFrames().isEmpty()||!background.isValid()||background.alpha()!=255)
        return capError(QStringLiteral("unsupported document structure, background or size"));
    Script s;
    QJsonObject settings=baseline.settings;
    auto base=fontValue(doc.defaultFont());
    const auto old=settings.value("defaultStyle").toObject();
    base.insert("foreground",old.value("foreground"));base.insert("highlight",old.value("highlight"));
    settings.insert("defaultStyle",base);settings.insert("blankFactor",blankFactor(doc));settings.insert("background",background.name(QColor::HexArgb).toUpper());
    s.settings=settings;s.text.reserve(doc.characterCount()-1);
    int index=0;
    for(auto b=doc.begin();b.isValid();b=b.next(),++index){
        if(!blockSupported(b))return capError(QStringLiteral("unsupported paragraph format"));
        if(b.position()!=s.text.size())return capError(QStringLiteral("unexpected document offsets"));
        const auto text=b.text();
        // A soft separator inside a block is not a paragraph break.
        if(text.contains(QChar(0x2028))||text.contains(QChar(0x2029)))return capError(QStringLiteral("unsupported soft line separator"));
        s.text+=text;if(b.next().isValid())s.text+=u'\n';
        QJsonObject p;
        const auto a=alignValue(b.blockFormat().alignment());
        if(a.isEmpty())return capError(QStringLiteral("unsupported paragraph alignment"));
        if(a!=settings.value("alignment").toString())p.insert("alignment",a);
        const auto row=rowFactor(b);if(row!=settings.value("rowFactor").toDouble())p.insert("rowFactor",row);
        QJsonObject initial;
        if(!charValue(b.charFormat(),base,doc.defaultFont(),initial))return capError(QStringLiteral("unsupported initial character format"));
        if(!initial.isEmpty())p.insert("initialStyle",initial);
        if(!p.isEmpty())s.paragraphs.append(Paragraph{index,p});
        int last=b.position();
        for(auto it=b.begin();!it.atEnd();++it){
            const auto f=it.fragment();if(!f.isValid())continue;
            if(f.position()!=last||f.length()<=0)return capError(QStringLiteral("invalid document fragments"));
            QJsonObject style;
            if(!charValue(f.charFormat(),base,doc.defaultFont(),style))return capError(QStringLiteral("unsupported character format"));
            if(!style.isEmpty()){
                if(!s.characterRuns.isEmpty()&&s.characterRuns.back().start>=b.position()&&s.characterRuns.back().start+s.characterRuns.back().length==f.position()&&s.characterRuns.back().style==style)
                    s.characterRuns.back().length+=f.length();
                else s.characterRuns.append(CharacterRun{f.position(),f.length(),style});
            }
            last+=f.length();
        }
        if(last!=b.position()+text.size())return capError(QStringLiteral("incomplete document fragments"));
    }
    auto raw=doc.toRawText();raw.replace(QChar(0x2029),u'\n');
    if(s.text!=raw)return capError(QStringLiteral("raw document text mismatch"));
    CaptureResult result;result.script=std::move(s);return result;
}
CaptureResult captureDocument(const QTextDocument &doc,const DocumentBaseline &baseline,const QColor &background,OutputSchema schema){
    auto result=captureDocumentValue(doc,baseline,background);
    if(!result.ok())return result;
    const auto check=encode(result.script,true,schema);
    if(!check.ok())return capError(check.diagnostic);
    return result;
}
EncodeResult exportPlainDocument(const QTextDocument &doc){
    if(doc.characterCount()>MaxTextUnits+1||!doc.rootFrame()->childFrames().isEmpty())
        return {{},QStringLiteral("unsupported document structure or size")};
    Script s;s.text.reserve(doc.characterCount()-1);
    for(auto b=doc.begin();b.isValid();b=b.next()){
        if(b.textList()||b.position()!=s.text.size())
            return {{},QStringLiteral("unsupported document structure or offsets")};
        const auto text=b.text();
        if(text.contains(QChar(0x2028))||text.contains(QChar(0x2029)))
            return {{},QStringLiteral("unsupported soft line separator")};
        s.text+=text;if(b.next().isValid())s.text+=u'\n';
    }
    auto raw=doc.toRawText();raw.replace(QChar(0x2029),u'\n');
    if(s.text!=raw)return {{},QStringLiteral("raw document text mismatch")};
    return encode(s,false);
}
StagedDocument stageRebasedSettings(const QTextDocument &document,const DocumentBaseline &oldBaseline,
    const QColor &oldBackground,const QJsonObject &newSettings,OutputSchema schema){
    // Validate both source and destination before constructing any live edit.
    const auto captured=captureDocument(document,oldBaseline,oldBackground,schema);
    if(!captured.ok())return stageError(captured.diagnostic);
    Script settingsOnly;settingsOnly.settings=newSettings;
    const auto valid=encode(settingsOnly,true,schema);
    if(!valid.ok())return stageError(valid.diagnostic);
    Script target=captured.script;
    const auto old=target.settings->value("defaultStyle").toObject();
    // Whole-document edits may store explicit values on every fragment.
    // Equal-to-old-base values have inherited semantics here; distinct
    // values are intentional local overrides. Keep paired fields together.
    const auto sparse=[&](QJsonObject style){
        for(auto k:{"fontFamilies","weight","italic","underline","strike","foreground","highlight"})
            if(style.contains(k)&&style.value(k)==old.value(k))style.remove(k);
        for(const auto &pair:{std::pair<const char*,const char*>{"fontSize","sizeUnit"},{"spacing","spacingType"}})
            if(style.contains(pair.first)&&style.contains(pair.second)&&
                style.value(pair.first)==old.value(pair.first)&&style.value(pair.second)==old.value(pair.second)){
                style.remove(pair.first);style.remove(pair.second);
            }
        return style;
    };
    QVector<CharacterRun> runs;
    for(auto run:target.characterRuns){
        run.style=sparse(run.style);
        if(!run.style.isEmpty())runs.append(std::move(run));
    }
    target.characterRuns=std::move(runs);
    QVector<Paragraph> paragraphs;
    for(auto para:target.paragraphs){
        if(para.style.contains("initialStyle")){
            const auto initial=sparse(para.style.value("initialStyle").toObject());
            if(initial.isEmpty())para.style.remove("initialStyle");else para.style.insert("initialStyle",initial);
        }
        if(!para.style.isEmpty())paragraphs.append(std::move(para));
    }
    target.paragraphs=std::move(paragraphs);
    target.settings=newSettings;
    return stageDocument(target,{newSettings},schema);
}
StagedDocument stageDocument(const Script &input,const DocumentBaseline &plainBaseline,OutputSchema schema){
    Script s=input;
    if(!s.settings){
        if(!s.characterRuns.isEmpty()||!s.paragraphs.isEmpty())return stageError(QStringLiteral("plain input cannot carry positional styles"));
        s.settings=plainBaseline.settings;
    }
    const auto checked=encode(s,true,schema);if(!checked.ok())return stageError(checked.diagnostic);
    const auto settings=*s.settings;
    const auto base=settings.value("defaultStyle").toObject();
    auto doc=std::make_unique<QTextDocument>();doc->setUndoRedoEnabled(false);
    doc->setDefaultFont(makeFont(base));setBlankFactor(*doc,settings.value("blankFactor").toDouble());
    initializeGlobalChoices(*doc,makeChar({},base),settings.value("rowFactor").toDouble(),alignment(settings.value("alignment")));
    QTextCursor c(doc.get());
    int index=0;qsizetype para=0,run=0,start=0;
    for(;;){
        auto end=s.text.indexOf(u'\n',start);if(end<0)end=s.text.size();
        QJsonObject p;
        if(para<s.paragraphs.size()&&s.paragraphs[para].index==index)p=s.paragraphs[para++].style;
        const auto initial=makeChar(p.value("initialStyle").toObject(),base);
        const auto bf=makeBlock(p,settings);
        if(index==0){c.setBlockFormat(bf);c.setBlockCharFormat(initial);}
        else c.insertBlock(bf,initial);
        const auto defaultChar=makeChar({},base);
        auto at=start;
        while(run<s.characterRuns.size()&&s.characterRuns[run].start<end){
            const auto &r=s.characterRuns[run++];
            if(r.start>at)c.insertText(s.text.mid(at,r.start-at),defaultChar);
            c.insertText(s.text.mid(r.start,r.length),makeChar(r.style,base));at=r.start+r.length;
        }
        if(at<end)c.insertText(s.text.mid(at,end-at),defaultChar);
        // Explicitly preserve paragraph initial format separately from runs.
        QTextCursor bc(c.block());bc.setBlockCharFormat(initial);
        ++index;
        if(end==s.text.size())break;
        start=end+1;
    }
    auto raw=doc->toRawText();raw.replace(QChar(0x2029),u'\n');
    if(raw!=s.text||doc->characterCount()!=s.text.size()+1||run!=s.characterRuns.size()||para!=s.paragraphs.size())return stageError(QStringLiteral("staged document text or offsets mismatch"));
    doc->setUndoRedoEnabled(true);doc->clearUndoRedoStacks();doc->setModified(false);
    StagedDocument out;out.document=std::move(doc);out.settings=settings;out.background=QColor(settings.value("background").toString());
    if(schema==OutputSchema::Geometry){
        out.geometry=output::Geometry::fromJson(settings.value("output").toObject());
        if(!out.geometry)return stageError(QStringLiteral("invalid staged output geometry"));
    }
    return out;
}
}
