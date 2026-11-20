# Génère un fichier C++ embarquant des fichiers texte (sources HLSL) en
# tableaux d'octets. Appel : cmake -DOUT=... -DBASE=... -DFILES="a|b" -P EmbedFiles.cmake
string(REPLACE "|" ";" FILES "${FILES}")
set(header "${OUT}.h")
set(source "${OUT}.cpp")
file(WRITE "${header}" "// Généré par cmake/EmbedFiles.cmake — ne pas modifier.\n#pragma once\n#include <cstddef>\n"
    "struct EmbeddedShaderFile { const char *name; const unsigned char *data; std::size_t size; };\n"
    "extern const EmbeddedShaderFile kLigtShaderFiles[];\nextern const std::size_t kLigtShaderFileCount;\n")
set(body "// Généré par cmake/EmbedFiles.cmake — ne pas modifier.\n#include \"ligt_shader_sources.h\"\n")
set(table "")
set(index 0)
foreach(f IN LISTS FILES)
    file(READ "${BASE}/${f}" hex HEX)
    string(LENGTH "${hex}" hexlen)
    math(EXPR size "${hexlen} / 2")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    string(APPEND body "static const unsigned char kFile${index}[] = {${bytes}0x00};\n")
    string(APPEND table "    {\"${f}\", kFile${index}, ${size}},\n")
    math(EXPR index "${index} + 1")
endforeach()
string(APPEND body "const EmbeddedShaderFile kLigtShaderFiles[] = {\n${table}};\n"
    "const std::size_t kLigtShaderFileCount = ${index};\n")
file(WRITE "${source}" "${body}")
