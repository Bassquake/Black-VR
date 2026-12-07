# run at every build (cmake -P), not just at configure, so the log's "build <commit>" is the commit actually built.
# -dirty: tracked files changed since that commit. file(CONFIGURE) leaves the header alone when the text is the same,
# so main.cpp is only recompiled when the stamp changes.
# in: REPO, OUT, GIT (may be empty)
set(commit "unknown")
if(GIT)
    execute_process(COMMAND ${GIT} rev-parse --short HEAD WORKING_DIRECTORY ${REPO}
                    OUTPUT_VARIABLE head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE failed)
    if(NOT failed AND head)
        set(commit ${head})
        execute_process(COMMAND ${GIT} status --porcelain --untracked-files=no WORKING_DIRECTORY ${REPO}
                        OUTPUT_VARIABLE changes OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(changes)
            string(APPEND commit "-dirty")
        endif()
    endif()
endif()
file(CONFIGURE OUTPUT ${OUT} CONTENT "#define BLACK_COMMIT \"${commit}\"\n")
