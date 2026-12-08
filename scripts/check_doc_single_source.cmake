# Guard against duplicated documentation (see docs/doc-ownership.md).
#
# Every fact has exactly one owner document. This script finds the two mechanically detectable violations:
#   1. A sentence or table cell of at least MIN_LENGTH characters that appears in two different files under
#      spec/ or docs/ (copy-paste duplication). Entries in scripts/doc-single-source-allowlist.txt are skipped:
#      one substring per line, '#' starts a comment.
#   2. A normative RFC 2119 keyword (MUST, SHALL, SHOULD in capitals) outside spec/. Requirements live in the spec;
#      other documents reference them by anchor (REQ-..., section number) instead of restating them.
#
# Pure CMake on purpose: it runs identically on Windows, Linux and macOS without a Python dependency.
# Usage: cmake -P scripts/check_doc_single_source.cmake   (exit code 0 = clean, 1 = violations)

cmake_minimum_required(VERSION 3.20)  # policies for IN_LIST and string(FIND)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

set(MIN_LENGTH 80)
# Files that may repeat text or use normative keywords: the end-user guide and the documents that define the rules.
set(EXEMPT_FILES
    "docs/USER_GUIDE.md"
    "docs/spec-writing-guardrails.md"
    "docs/doc-ownership.md")

file(GLOB_RECURSE DOC_FILES "${REPO_ROOT}/spec/*.md" "${REPO_ROOT}/docs/*.md")
list(SORT DOC_FILES)

set(ALLOWED "")
if(EXISTS "${REPO_ROOT}/scripts/doc-single-source-allowlist.txt")
    file(STRINGS "${REPO_ROOT}/scripts/doc-single-source-allowlist.txt" ALLOW_LINES)
    foreach(ALLOW_LINE IN LISTS ALLOW_LINES)
        if(NOT ALLOW_LINE STREQUAL "" AND NOT ALLOW_LINE MATCHES "^#")
            list(APPEND ALLOWED "${ALLOW_LINE}")
        endif()
    endforeach()
endif()

# CMake lists break on ';' and unbalanced brackets, so they are masked while a file is processed.
function(mask_text OUT_VAR TEXT)
    string(REPLACE ";" "<SEMI>" TEXT "${TEXT}")
    string(REPLACE "[" "<LB>" TEXT "${TEXT}")
    string(REPLACE "]" "<RB>" TEXT "${TEXT}")
    set(${OUT_VAR} "${TEXT}" PARENT_SCOPE)
endfunction()

set(DUPLICATES "")
set(KEYWORD_HITS "")

foreach(FILE_PATH IN LISTS DOC_FILES)
    file(RELATIVE_PATH REL "${REPO_ROOT}" "${FILE_PATH}")
    if(REL IN_LIST EXEMPT_FILES)
        continue()
    endif()

    file(READ "${FILE_PATH}" TEXT)
    string(REPLACE "\r" "" TEXT "${TEXT}")
    mask_text(TEXT "${TEXT}")
    string(REPLACE "\n" ";" LINES "${TEXT}")

    set(IN_FENCE FALSE)
    set(LINE_NUMBER 0)
    foreach(LINE IN LISTS LINES)
        math(EXPR LINE_NUMBER "${LINE_NUMBER} + 1")
        if(LINE MATCHES "^[ \t]*```")
            if(IN_FENCE)
                set(IN_FENCE FALSE)
            else()
                set(IN_FENCE TRUE)
            endif()
            continue()
        endif()
        if(IN_FENCE)
            continue()
        endif()

        # Check 2: normative keywords outside the spec.
        if(REL MATCHES "^docs/" AND LINE MATCHES "(^|[^A-Za-z])(MUST|SHALL|SHOULD)([^A-Za-z]|$)")
            list(APPEND KEYWORD_HITS "${REL}:${LINE_NUMBER}")
        endif()

        # Check 1: split into table cells and sentences, normalise, and compare.
        string(REPLACE "|" ";" PARTS "${LINE}")
        foreach(PART IN LISTS PARTS)
            string(REPLACE ". " ".;" SENTENCES "${PART}")
            foreach(SENTENCE IN LISTS SENTENCES)
                string(REGEX REPLACE "^[ \t>*#0-9.-]+" "" NORMAL "${SENTENCE}")
                string(REGEX REPLACE "[ \t]+" " " NORMAL "${NORMAL}")
                string(STRIP "${NORMAL}" NORMAL)
                string(LENGTH "${NORMAL}" NORMAL_LENGTH)
                if(NORMAL_LENGTH LESS MIN_LENGTH)
                    continue()
                endif()
                set(IS_ALLOWED FALSE)
                foreach(ALLOW IN LISTS ALLOWED)
                    string(FIND "${NORMAL}" "${ALLOW}" ALLOW_POSITION)
                    if(NOT ALLOW_POSITION EQUAL -1)
                        set(IS_ALLOWED TRUE)
                        break()
                    endif()
                endforeach()
                if(IS_ALLOWED)
                    continue()
                endif()
                string(MD5 HASH "${NORMAL}")
                if(DEFINED SEEN_${HASH} AND NOT "${SEEN_${HASH}}" STREQUAL "${REL}")
                    string(SUBSTRING "${NORMAL}" 0 100 EXCERPT)
                    list(APPEND DUPLICATES "${SEEN_${HASH}} and ${REL}:${LINE_NUMBER}: \"${EXCERPT}...\"")
                elseif(NOT DEFINED SEEN_${HASH})
                    set(SEEN_${HASH} "${REL}")
                endif()
            endforeach()
        endforeach()
    endforeach()
endforeach()

if(DUPLICATES OR KEYWORD_HITS)
    message("Documentation single-source guard FAILED (rules: docs/doc-ownership.md).")
    if(DUPLICATES)
        message("Text repeated in two files. Keep it in its owner document and reference it from the other:")
        foreach(ENTRY IN LISTS DUPLICATES)
            string(REPLACE "<SEMI>" ";" ENTRY "${ENTRY}")
            string(REPLACE "<LB>" "[" ENTRY "${ENTRY}")
            string(REPLACE "<RB>" "]" ENTRY "${ENTRY}")
            message("  ${ENTRY}")
        endforeach()
    endif()
    if(KEYWORD_HITS)
        message("Normative keyword (MUST, SHALL, SHOULD) outside spec/. State requirements in the spec and reference the REQ anchor:")
        foreach(ENTRY IN LISTS KEYWORD_HITS)
            message("  ${ENTRY}")
        endforeach()
    endif()
    message(FATAL_ERROR "Documentation single-source guard: violations found.")
endif()

message(STATUS "Documentation single-source guard: OK")
