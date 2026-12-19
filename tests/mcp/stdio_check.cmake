# The editor's MCP server end to end (docs/editor-mcp.md): pipes session.jsonl into `d2k --mcp` and checks the
# answers. Without game data only the protocol is checked (the map tools then say the data folder is missing).
# -DD2K=<d2k> -DDATA=<data dir> -DWORK=<scratch dir>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/user")
execute_process(COMMAND "${D2K}" --mcp --data "${DATA}" --user-dir "${WORK}/user" --user-maps-dir "${WORK}/usermaps"
                INPUT_FILE "${CMAKE_CURRENT_LIST_DIR}/session.jsonl" OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "d2k --mcp exited with ${rc}: ${err}")
endif()
string(REGEX MATCHALL "\n" lines "${out}")
list(LENGTH lines n)
if(NOT n EQUAL 18)  # every request answered (the notification is not)
    message(FATAL_ERROR "expected 18 answers, got ${n}:\n${out}")
endif()
foreach(want "\"id\":1,\"result\":{\"protocolVersion\":\"2025-06-18\"" "\"name\":\"mission_add_event\"" "\"id\":18,\"result\":{}"
             "\"id\":16,\"result\":{\"content\""
             "\"id\":17,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"The game is not listening")
    string(FIND "${out}" "${want}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "missing ${want} in:\n${out}")
    endif()
endforeach()
if(EXISTS "${DATA}/bin" OR EXISTS "${DATA}/BIN")
    foreach(want "\"id\":16,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"test_map needs the live link" "New mission 64 x 64" "Base for side 1 (Emperor" "every 1:00" "0 error(s)" "\"mimeType\":\"image/png\""
                 "Saved as user map STDIO_CHECK" "\"id\":15,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"\\\"H5V1\\\" is original game data")
        string(FIND "${out}" "${want}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "missing ${want} in:\n${out}")
        endif()
    endforeach()
    if(NOT EXISTS "${WORK}/usermaps/STDIO_CHECK/data/Missions/STDIO_CHECK.MAP")
        message(FATAL_ERROR "the saved user mission is missing")
    endif()
endif()
message(STATUS "d2k --mcp: ${n} answers checked")
