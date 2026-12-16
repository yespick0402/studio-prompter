#include "script_txt.hpp"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <iostream>
#include <stdexcept>
using namespace prompter::txt;
static int checks=0;
static void check(bool ok,const char *what){if(!ok)throw std::runtime_error(what);++checks;std::cout<<"PASS "<<what<<"\n";}
static QByteArray mutate(const QByteArray &bytes,const QByteArray &from,const QByteArray &to){
    auto x=bytes;auto p=x.indexOf(from);if(p<0)throw std::runtime_error("missing fixture token");x.replace(p,from.size(),to);return x;
}
static QByteArray modify(const QByteArray &bytes,const QString &key,const QJsonValue &value){
    const auto p=bytes.lastIndexOf(header().toUtf8())+header().toUtf8().size();
    const auto end=bytes.lastIndexOf(footer().toUtf8());
    auto o=QJsonDocument::fromJson(bytes.mid(p,end-p)).object();o.insert(key,value);
    return bytes.left(p)+QJsonDocument(o).toJson(QJsonDocument::Compact)+bytes.mid(end);
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        Script s;s.text=QStringLiteral("\n한글 English 😀👩‍💻 e\u0301 \u1100\u1161\t\u00a0\u200b\n\n끝\n");
        s.settings=defaultSettings();s.settings->insert("blankFactor",0);
        const auto emoji=int(s.text.indexOf(QStringLiteral("😀")));
        s.characterRuns={{1,2,QJsonObject{{"foreground","#FFFF0000"},{"weight",700}}},{emoji,2,QJsonObject{{"highlight","#00000000"},{"italic",true},{"underline",false},{"strike",true},{"fontFamilies",QJsonArray{QStringLiteral("Test"),QStringLiteral("Fallback")}},{"fontSize",48},{"sizeUnit","px"},{"spacing",-2.5},{"spacingType","absolute"}}}};
        s.paragraphs={{0,QJsonObject{{"rowFactor",2.5},{"initialStyle",QJsonObject{{"highlight",QJsonValue(QJsonValue::Null)}}}}},{2,QJsonObject{{"alignment","right"}}},{4,QJsonObject{{"rowFactor",3.0}}}};
        auto enc=encode(s,true);check(enc.ok(),"native encode");
        auto d=decode(enc.bytes);check(d.kind==Kind::Native&&d.script.text==s.text,"exact Unicode native body");
        check(d.script.settings==s.settings&&d.script.characterRuns.size()==2&&d.script.characterRuns[1].style==s.characterRuns[1].style,"all supported style properties");
        check(d.script.paragraphs.size()==3&&d.script.paragraphs[0].style==s.paragraphs[0].style&&d.script.paragraphs[2].index==4,"empty and terminal paragraph styles");
        check(encode(d.script,true).bytes==enc.bytes,"deterministic native re-encode");
        auto p=encode(s,false);check(p.ok()&&p.bytes==s.text.toUtf8(),"pure export exactly text");
        auto pd=decode(p.bytes);check(pd.kind==Kind::Plain&&!pd.script.settings&&pd.script.characterRuns.isEmpty()&&pd.script.text==s.text,"plain value no positional or global overrides");
        for(const auto &t:{QString(),QStringLiteral("\n"),QStringLiteral("\n\n"),QStringLiteral(" \t\n\n ")}){
            Script x;x.text=t;x.settings=defaultSettings();auto e=encode(x,true);auto y=decode(e.bytes);
            check(e.ok()&&y.kind==Kind::Native&&y.script.text==t&&decode(encode(x,false).bytes).script.text==t,"empty and whitespace exact roundtrip");
        }
        check(decode(QByteArray::fromHex("efbbbf")+enc.bytes).kind==Kind::Native,"UTF8 BOM native");
        auto crlf=enc.bytes;crlf.replace("\n","\r\n");check(decode(crlf).kind==Kind::Native&&decode(crlf).script.text==s.text,"CRLF normalization before hash");
        auto cr=enc.bytes;cr.replace("\n","\r");check(decode(cr).kind==Kind::Native,"lone CR normalization");
        for(bool le:{true,false}){
            QByteArray b=QByteArray::fromHex(le?"fffe":"feff");for(auto c:s.text){auto u=c.unicode();b.append(char(le?u&255:u>>8));b.append(char(le?u>>8:u&255));}
            auto y=decode(b);check(y.kind==Kind::Plain&&y.script.text==s.text,"UTF16 BOM strict read");
        }
        for(auto b:{QByteArray::fromHex("c080"),QByteArray::fromHex("f09f"),QByteArray::fromHex("eda080"),QByteArray::fromHex("fffe00d8"),QByteArray::fromHex("feff00"),QByteArray::fromHex("fffe0000"),QByteArray("a\0b",3)})check(!decode(b).ok(),"malformed encoding or unsupported NUL rejected");
        Script unsupported;unsupported.text=QStringLiteral("x\u2028y");check(!encode(unsupported,false).ok()&&!decode(unsupported.text.toUtf8()).ok(),"unsupported separator explicit reject");
        unsupported.text=QStringLiteral("x\r\ny");check(!encode(unsupported,false).ok(),"noncanonical input rejected before write");
        auto edited=decode(QByteArray("changed\n")+enc.bytes);
        check(edited.kind==Kind::EditedBody&&edited.script.text==QStringLiteral("changed\n")+s.text&&edited.script.settings==s.settings&&edited.script.characterRuns.isEmpty()&&edited.script.paragraphs.isEmpty()&&!edited.diagnostic.isEmpty(),"body edit retains globals only");
        check(decode(modify(enc.bytes,"version",2)).kind==Kind::Error,"unknown version");
        check(decode(modify(enc.bytes,"textSha256","not a hash")).kind==Kind::Error,"malformed hash");
        check(decode(modify(enc.bytes,"settings",QJsonObject{})).kind==Kind::Error,"incomplete settings");
        check(decode(mutate(enc.bytes,"\"version\": 1","\"version\": 1, \"version\": 1")).kind==Kind::Error,"duplicate key");
        check(decode(mutate(enc.bytes,"\"version\": 1","\"version\": 1, \"\\u0076ersion\": 1")).kind==Kind::Error,"escaped duplicate key");
        check(decode(mutate(enc.bytes,"\"weight\": 700","\"weight\": 700, \"evil\": true")).kind==Kind::Error,"unknown style key");
        check(decode(enc.bytes.left(enc.bytes.size()-15)).kind==Kind::Error,"truncated footer");
        check(decode(enc.bytes+"extra").kind==Kind::Error,"suffix extra text rejected");
        check(decode(enc.bytes,true).kind==Kind::Plain&&decode(enc.bytes,true).script.text.toUtf8()==enc.bytes,"explicit open as plain preserves entire footer");
        auto bad=s;bad.characterRuns[1].start=emoji+1;bad.characterRuns[1].length=1;check(!encode(bad,true).ok(),"surrogate split rejected");
        bad=s;bad.characterRuns[1].start=2;check(!encode(bad,true).ok(),"overlap rejected");
        bad=s;bad.characterRuns[0].start=0;check(!encode(bad,true).ok(),"run crossing newline rejected");
        bad=s;bad.characterRuns[0].length=MaxTextUnits;check(!encode(bad,true).ok(),"range overflow rejected");
        bad=s;bad.paragraphs[2].index=5;check(!encode(bad,true).ok(),"paragraph outside body");
        QJsonArray invalidRuns{QJsonObject{{"start",emoji+1},{"length",1},{"style",QJsonObject{{"italic",true}}}}};
        check(decode(modify(enc.bytes,"characterRuns",invalidRuns)).kind==Kind::Error,"reader validates surrogate ranges");
        invalidRuns.append(QJsonObject{{"start",0},{"length",1},{"style",QJsonObject{{"italic",true}}}});
        check(decode(modify(enc.bytes,"characterRuns",invalidRuns)).kind==Kind::Error,"reader validates ordering");
        Script marker;marker.text=QStringLiteral("prose")+header()+QStringLiteral("not metadata\n");marker.settings=defaultSettings();
        check(decode(encode(marker,false).bytes).kind==Kind::Plain,"ordinary marker prose");
        check(decode(encode(marker,true).bytes).script.text==marker.text,"marker collision with valid suffix");
        marker.text=QStringLiteral("body\n\n--- [프롬프터 설정값] ---\n{\"c\":{}}");
        check(decode(encode(marker,false).bytes).kind==Kind::LegacyNeedsConversion&&decode(encode(marker,false).bytes,true).script.text==marker.text,"legacy routed without dropping content");
        marker.text=QStringLiteral("body\n\n=== [STUDIO_PROMPTER_PROJECT_SETTINGS_DO_NOT_EDIT_BELOW] ===\n{\"config\":{}}");
        check(decode(encode(marker,false).bytes).kind==Kind::LegacyNeedsConversion,"older marker routed");
        check(decode(encode(marker,true).bytes).script.text==marker.text,"legacy marker inside native body");
        Script deep;deep.text="x";deep.settings=defaultSettings();auto base=encode(deep,true);
        check(decode(mutate(base.bytes,"\"version\": 1",QByteArray("\"version\": ")+QByteArray(40,'[')+"1"+QByteArray(40,']'))).kind==Kind::Error,"depth bound");
        for(int n:{100000,MaxTextUnits}){
            Script x;x.text=QString(n,u'가');x.settings=defaultSettings();QElapsedTimer timer;timer.start();
            auto e=encode(x,true);auto y=decode(e.bytes);check(e.ok()&&y.kind==Kind::Native&&y.script.text==x.text,"large exact roundtrip");
            std::cout<<"TXT_METRICS units="<<n<<" bytes="<<e.bytes.size()<<" roundtrip_ms="<<timer.elapsed()<<"\n";
        }
        Script huge;huge.text=QString(MaxTextUnits+1,u'x');check(!encode(huge,false).ok()&&!decode(huge.text.toUtf8()).ok(),"document limit");
        check(!decode(QByteArray(MaxFileBytes+1,'x')).ok(),"file byte limit");

        const auto kr=QByteArray::fromHex("c7d1b1db0d0a8141");
        check(!decode(kr).ok(),"Korean bytes never guessed as Unicode");
        auto cp=decode(kr,false,TextEncoding::CP949);
        check(cp.kind==Kind::Plain&&cp.script.text==QStringLiteral("한글\n갂"),"explicit CP949 common and extended Hangul");
        check(!decode(kr,false,TextEncoding::EUCKR).ok(),"EUC-KR rejects CP949 extension");
        const auto eu=QByteArray::fromHex("c7d1b1db0d0ab0a1");
        auto ek=decode(eu,false,TextEncoding::EUCKR);
        check(ek.kind==Kind::Plain&&ek.script.text==QStringLiteral("한글\n가"),"explicit EUC-KR standard Hangul");
        check(decode(eu,false,TextEncoding::CP949).script.text==ek.script.text,"shared Korean repertoire");
        for(auto b:{QByteArray::fromHex("81"),QByteArray::fromHex("8130"),QByteArray::fromHex("ff"),QByteArray::fromHex("a1ff"),QByteArray::fromHex("efbbbf"),QByteArray::fromHex("fffe"),QByteArray("x\0y",3)})
            check(!decode(b,false,TextEncoding::CP949).ok(),"invalid Korean bytes or Unicode BOM rejected");
        check(!decode(QByteArray::fromHex("a1"),false,TextEncoding::EUCKR).ok(),"truncated EUC-KR");
        check(encode(cp.script,false).bytes==QStringLiteral("한글\n갂").toUtf8(),"Korean import always exports canonical UTF8");
        const auto legacy=QByteArray::fromHex("c7d1b1db0a0a2d2d2d205bc7c1b7d2c7c1c5cd20bcb3c1a4b0aa5d202d2d2d0a")+"{\"c\":{}}";
        check(decode(legacy,false,TextEncoding::CP949).kind==Kind::LegacyNeedsConversion,"Korean legacy marker routed");
        auto kl=importLegacy(legacy,TextEncoding::EUCKR);
        check(kl.kind==Kind::LegacyConverted&&kl.script.text==QStringLiteral("한글")&&encode(kl.script,true).ok(),"EUC-KR legacy envelope converted");


        // Editable external format is isolated from canonical recovery bytes.
        auto es=s;es.settings->insert("output",defaultSettings(OutputSchema::Geometry).value("output"));
        auto g=es.settings->value("output").toObject();g.insert("marginLeft",1234);g.insert("leadThicknessHalfPx",3);g.insert("startMode","custom");g.insert("startPosition",11789);es.settings->insert("output",g);
        auto df=es.settings->value("defaultStyle").toObject();df.insert("fontFamilies",QJsonArray{QStringLiteral("맑은 고딕")});es.settings->insert("defaultStyle",df);
        const auto canonical=encode(es,true,OutputSchema::Geometry);
        auto editable=encodeEditable(es);check(editable.ok(),"editable encode");
        check(editable.bytes.contains(QStringLiteral("글꼴 = 맑은 고딕").toUtf8())&&editable.bytes.contains(QStringLiteral("왼쪽 여백 (%) = 12.34").toUtf8()),"editable Korean labels and exact percentage units");
        auto ed=decodeEditable(editable.bytes);
        check(ed.kind==Kind::Native&&encode(ed.script,true,OutputSchema::Geometry).bytes==canonical.bytes,"editable lossless all settings and ranges");
        check(encodeEditable(ed.script).bytes==editable.bytes,"editable deterministic re-encode");
        auto changed=mutate(editable.bytes,QStringLiteral("글자 크기 = 45").toUtf8(),QStringLiteral("글자 크기 = 55").toUtf8());
        changed=mutate(changed,QStringLiteral("왼쪽 여백 (%) = 12.34").toUtf8(),QStringLiteral("왼쪽 여백 (%) = 20").toUtf8());
        auto ec=decodeEditable(changed);
        check(ec.kind==Kind::Native&&ec.script.settings->value("defaultStyle").toObject().value("fontSize").toInt()==55&&ec.script.settings->value("output").toObject().value("marginLeft").toInt()==2000&&ec.script.characterRuns.size()==2,"manual global setting edits preserve positional styles");
        auto bodyEdited=decodeEditable(QByteArray("changed\n")+editable.bytes);
        check(bodyEdited.kind==Kind::EditedBody&&bodyEdited.script.characterRuns.isEmpty()&&bodyEdited.script.paragraphs.isEmpty()&&bodyEdited.script.settings==es.settings,"editable body edit discards stale ranges");
        auto editableCrlf=editable.bytes;editableCrlf.replace("\n","\r\n");
        check(decodeEditable(QByteArray::fromHex("efbbbf")+editableCrlf).kind==Kind::Native,"editable BOM CRLF");
        for(const auto &pair:QVector<QPair<QString,QString>>{
            {QStringLiteral("형식 버전 = 3"),QStringLiteral("형식 버전 = 4")},
            {QStringLiteral("글자 크기 = 45"),QStringLiteral("글자 크기 = 999")},
            {QStringLiteral("글자 크기 = 45"),QStringLiteral("글자 크기 = 45\n글자 크기 = 45")},
            {QStringLiteral("글자 크기 = 45"),QStringLiteral("알 수 없는 키 = 45")},
            {QStringLiteral("왼쪽 여백 (%) = 12.34"),QStringLiteral("왼쪽 여백 (%) = 12.345")},
            {QStringLiteral("리드선 두께 (px) = 1.5"),QStringLiteral("리드선 두께 (px) = 1.3")},
            {QStringLiteral("[부분 서식 2]"),QStringLiteral("[부분 서식 1]")},
            {QStringLiteral("글꼴 = 맑은 고딕"),QStringLiteral("글꼴 = [1]")},
            {QStringLiteral("기울임 = 사용 안 함"),QStringLiteral("기울임 = 실행")}}){
            check(!decodeEditable(mutate(editable.bytes,pair.first.toUtf8(),pair.second.toUtf8())).ok(),"editable rejects invalid or duplicate field/section");
        }
        check(!decodeEditable(editable.bytes+"extra").ok()&&!decodeEditable(editable.bytes.left(editable.bytes.size()-10)).ok(),"editable rejects extra suffix and truncated footer");
        auto edge=es;auto edgeStyle=df;edgeStyle.insert("fontFamilies",QJsonArray{QStringLiteral(" [이름] "),QStringLiteral("a\"b\\c")});edge.settings->insert("defaultStyle",edgeStyle);
        auto edgeBytes=encodeEditable(edge);auto edgeResult=decodeEditable(edgeBytes.bytes);
        check(edgeBytes.ok()&&edgeResult.kind==Kind::Native&&edgeResult.script.settings==edge.settings,"editable escaped and fallback font names");
        Script big;big.text=QString(100000,u'가');big.settings=defaultSettings(OutputSchema::Geometry);
        auto bigBytes=encodeEditable(big);check(bigBytes.ok()&&decodeEditable(bigBytes.bytes).script.text==big.text,"editable 100k exact body");
        check(encode(es,true,OutputSchema::Geometry).bytes==canonical.bytes&&decode(canonical.bytes,false,TextEncoding::Unicode,OutputSchema::Geometry).kind==Kind::Native,"canonical codec unchanged");

        check(decodeExternal(editable.bytes,false,TextEncoding::Unicode,OutputSchema::Geometry).kind==Kind::Native,"external router selects editable v3");
        check(decodeExternal(editable.bytes).kind==Kind::Error,"classic schema rejects editable v3");
        check(decodeExternal(editable.bytes,true,TextEncoding::Unicode,OutputSchema::Geometry).script.text.toUtf8()==editable.bytes,"explicit plain import retains editable footer");
        check(decodeExternal(canonical.bytes,false,TextEncoding::Unicode,OutputSchema::Geometry).kind==Kind::Native,"external router retains v2");
        check(decodeExternal(enc.bytes,false,TextEncoding::Unicode,OutputSchema::Geometry).kind==Kind::Native,"external router retains v1");
        auto collision=es;collision.text=QStringLiteral("body\n\n--- [STUDIO_PROMPTER_EDITABLE_V3] ---\n[문서 정보]\n--- [STUDIO_PROMPTER_EDITABLE_END] ---\n")+es.text;
        collision.characterRuns.clear();collision.paragraphs.clear();
        auto collisionV2=encode(collision,true,OutputSchema::Geometry);
        check(collisionV2.ok()&&decodeExternal(collisionV2.bytes,false,TextEncoding::Unicode,OutputSchema::Geometry).script.text==collision.text,"v2 body may contain editable delimiter");
        collision.text=QStringLiteral("body")+header()+QStringLiteral("{\"example\":true}")+footer()+QStringLiteral("\n")+es.text;
        auto collisionV3=encodeEditable(collision);
        check(collisionV3.ok()&&decodeExternal(collisionV3.bytes,false,TextEncoding::Unicode,OutputSchema::Geometry).script.text==collision.text,"v3 body may contain old delimiter");
        check(!decodeExternal(editable.bytes.left(editable.bytes.size()-10),false,TextEncoding::Unicode,OutputSchema::Geometry).ok(),"external router rejects truncated v3");
        auto orphan=mutate(editable.bytes,"STUDIO_PROMPTER_EDITABLE_V3","STUDIO_PROMPTER_BROKEN");
        check(!decodeExternal(orphan,false,TextEncoding::Unicode,OutputSchema::Geometry).ok(),"external router rejects orphan v3 end");

        std::cout<<"EDITABLE_TXT_CORE_PASS roundtrip=1 manual=1 body_guard=1 strict=1 canonical=1 live=pending\n";

        std::cout<<"TXT_CODEC_TESTS_PASS checks="<<checks<<"\n";return 0;
    }catch(const std::exception &e){std::cerr<<"TXT_CODEC_FAIL "<<e.what()<<"\n";return 1;}
}
