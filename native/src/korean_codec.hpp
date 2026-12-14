#pragma once
#include "script_txt.hpp"
namespace prompter::txt {
bool decodeKorean(const QByteArray &in,QString &out,TextEncoding encoding);
}
