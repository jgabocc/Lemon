# Amalgama oficial de SQLite. Se compila como objetivo aparte para que las
# advertencias del código de terceros no contaminen el resto del proyecto.
add_library(sqlite3 STATIC sqlite3.c)
target_include_directories(sqlite3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(sqlite3 PUBLIC
  SQLITE_ENABLE_FTS5
  SQLITE_THREADSAFE=1
  SQLITE_DEFAULT_WAL_SYNCHRONOUS=1
  SQLITE_LIKE_DOESNT_MATCH_BLOBS
  SQLITE_OMIT_DEPRECATED
  SQLITE_DQS=0)
set_target_properties(sqlite3 PROPERTIES FOLDER third_party)
