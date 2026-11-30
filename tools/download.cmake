# Downloads a file unless it is already there with the SHA-256 given, as FetchContent does with its archives.
#
# Usage: cmake -D URL=<url> -D SHA256=<hash> -D FILE=<path> -P tools/download.cmake
file(DOWNLOAD "${URL}" "${FILE}" EXPECTED_HASH SHA256=${SHA256} STATUS status)
# A failed download or a wrong hash stops the script. The status tells a download from a file that was already there.
list(GET status 1 result)
message(STATUS "${URL}: ${result}")
