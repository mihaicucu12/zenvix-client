cd /home/claude/sampui/plugin; L51=/home/claude/omp/open.mp/Server/Components/Rpg/lua
X="i686-w64-mingw32-g++ -std=c++17 -O2 -shared -static -s -w -msse2 -mfpmath=sse -I$L51 -D_USE_MATH_DEFINES"; L="/tmp/lw/*.o -ld3d9 -lgdi32 -lgdiplus -lole32 -lws2_32 -lcrypt32"
$X plugin.cpp -o ../zenvix.asi $L && $X -DTEST plugin.cpp -o /tmp/g/zenvix_test.asi $L && ls -la ../zenvix.asi
