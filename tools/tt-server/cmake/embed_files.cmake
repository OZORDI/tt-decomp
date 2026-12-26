# Writes the files of the web page and the data of the title into a header, so that the server is one
# program that needs no other file. Used with cmake -P by CMakeLists.txt.
function(append_bytes file)
    file(READ "${file}" hex HEX)
    string(REGEX REPLACE "(..)" "\\\\x\\1" escaped "${hex}")
    # Pieces of 40 bytes: a compiler may refuse long lines.
    string(REGEX REPLACE "((\\\\x..)(\\\\x..)?(\\\\x..)?(\\\\x..)?(\\\\x..)?(\\\\x..)?(\\\\x..)?(\\\\x..)?)" "\\1\"\n\"" escaped "${escaped}")
    set(text "\"${escaped}\"" PARENT_SCOPE)
endfunction()

set(output "// Made by cmake/embed_files.cmake\n#pragma once\n\n#include <string_view>\n\n")
string(APPEND output "namespace ttserver {\n\nstruct EmbeddedFile {\n  std::string_view name;\n")
string(APPEND output "  std::string_view type;\n  std::string_view text;\n};\n\n")
append_bytes("${ROOT}/titles/table-tennis.json")
string(APPEND output "inline constexpr std::string_view kDefaultTitle =\n${text};\n\n")
string(APPEND output "inline constexpr EmbeddedFile kWebFiles[] = {\n")
foreach(entry "index.html|text/html; charset=utf-8" "guide.css|text/css; charset=utf-8" "guide.js|text/javascript; charset=utf-8")
    string(REGEX MATCH "^[^|]+" name "${entry}")
    string(REGEX REPLACE "^[^|]+\\|" "" type "${entry}")
    append_bytes("${ROOT}/web/${name}")
    string(APPEND output "{\"${name}\", \"${type}\",\n${text}},\n")
endforeach()
string(APPEND output "};\n\n}  // namespace ttserver\n")
file(WRITE "${OUTPUT}" "${output}")
