# Copy the transitive runtime dependency closure of a target executable
# next to the executable, so it can run without extra PATH settings.
# Used for test executables that link shared VTK / GTest libraries.

if(POLICY CMP0207)
  cmake_policy(SET CMP0207 NEW)
endif()

file(GET_RUNTIME_DEPENDENCIES
  EXECUTABLES "${TARGET_FILE}"
  RESOLVED_DEPENDENCIES_VAR resolvedDependencies
  UNRESOLVED_DEPENDENCIES_VAR unresolvedDependencies
  CONFLICTING_DEPENDENCIES_PREFIX conflictingDependencies
  DIRECTORIES ${SEARCH_DIRECTORIES}
  PRE_EXCLUDE_REGEXES "api-ms-" "ext-ms-"
  POST_EXCLUDE_REGEXES ".*[Ww]indows.*" ".*[Ss]ystem32.*" ".*[Ss]ys[Ww][Oo][Ww]64.*"
)

foreach(dependency IN LISTS resolvedDependencies)
  file(COPY "${dependency}" DESTINATION "${DEST_DIR}")
endforeach()

foreach(conflictName IN LISTS conflictingDependencies_FILENAMES)
  list(GET conflictingDependencies_${conflictName} 0 candidate)
  file(COPY "${candidate}" DESTINATION "${DEST_DIR}")
endforeach()

if(unresolvedDependencies)
  message(STATUS "Unresolved runtime dependencies of ${TARGET_FILE}: ${unresolvedDependencies}")
endif()