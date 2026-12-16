# Generates a C++ header containing the contents of INPUT_FILE as a raw string
# literal named kEchoPageHtml in namespace echo_app.
if(NOT DEFINED INPUT_FILE OR NOT DEFINED OUTPUT_FILE)
  message(FATAL_ERROR "INPUT_FILE and OUTPUT_FILE must be defined")
endif()

file(READ "${INPUT_FILE}" HTML_CONTENT)

get_filename_component(OUTPUT_DIR "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")

file(WRITE "${OUTPUT_FILE}"
  "// Auto-generated from web/index.html by cmake/embed_html.cmake. Do not edit.\n"
  "#ifndef ECHO_APP_GENERATED_ECHO_PAGE_HTML_H_\n"
  "#define ECHO_APP_GENERATED_ECHO_PAGE_HTML_H_\n\n"
  "#include <string_view>\n\n"
  "namespace echo_app {\n\n"
  "inline constexpr std::string_view kEchoPageHtml = R\"ECHO_PAGE_HTML(${HTML_CONTENT})ECHO_PAGE_HTML\";\n\n"
  "}  // namespace echo_app\n\n"
  "#endif  // ECHO_APP_GENERATED_ECHO_PAGE_HTML_H_\n"
)
