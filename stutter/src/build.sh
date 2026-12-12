x86_64-w64-mingw32-g++ -O2 -std=c++17 -mcx16 -shared -static -static-libgcc -static-libstdc++ -o version.dll h2a_stutter_fix.cpp version_proxy.S version.def -lz -s
# needs the mingw-w64 zlib package (e.g. libz-mingw-w64-dev on Debian/Ubuntu)
# self-tests under Wine: -DHT_TEST (hitch tracer) / -DHT_TEST2 (shader precache) export ht_selftest / sc_selftest
