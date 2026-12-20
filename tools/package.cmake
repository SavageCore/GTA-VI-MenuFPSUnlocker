# Build a release asset locally. Publishing is always a separate step.
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(STAGE "${OUTPUT}/stage")
set(ZIP "${OUTPUT}/MenuFPSUnlocker-${TAG}-win64.zip")
file(MAKE_DIRECTORY "${STAGE}/docs" "${STAGE}/tools")
set(FILES README.md LICENSE docs/development.md docs/benchmarks.md
          docs/plugin-samples.csv docs/runtime-samples.csv tools/measure.ps1)
foreach(FILE IN LISTS FILES)
  file(COPY_FILE "${ROOT}/${FILE}" "${STAGE}/${FILE}")
endforeach()
file(COPY_FILE "${MINIZ_LICENSE}" "${STAGE}/docs/miniz-LICENSE.txt")
file(COPY_FILE "${PLUGIN}" "${STAGE}/MenuFPSUnlocker.asi")
file(SHA256 "${STAGE}/MenuFPSUnlocker.asi" HASH)
file(WRITE "${STAGE}/SHA256SUMS.txt" "${HASH}  MenuFPSUnlocker.asi\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${ZIP}" --format=zip
                ${FILES} docs/miniz-LICENSE.txt MenuFPSUnlocker.asi SHA256SUMS.txt
                WORKING_DIRECTORY "${STAGE}" COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${ZIP}" ZIP_HASH)
message(STATUS "${ZIP} (SHA-256 ${ZIP_HASH})")
