#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "utils/LanguageCode.hpp"
int main() {
    using namespace Utils;
    assert(languageFromCode("es") == Spanish && languageFromCode("es-419") == Spanish && languageFromCode("es-ES") == Spanish);
    assert(languageFromCode("de") == German && languageFromCode("en-GB") == English && languageFromCode("zh-Hant") == ChineseTraditional && languageFromCode("zh-CN") == Chinese);
    assert(languageFromCode("") == Default && languageFromCode("ja") == Default);
    assert(nameIndexFromCode("es") == 6 && nameIndexFromCode("es-ES") == 6 && nameIndexFromCode("es-419") == 5 && nameIndexFromCode("pt-BR") == 15);
    assert(nameIndexFromCode("zh-TW") == 13 && nameIndexFromCode("") == 0 && nameIndexFromCode("xx") == 0);
    puts("language: ok");
}
