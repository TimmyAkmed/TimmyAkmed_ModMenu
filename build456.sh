# Builds winmm.dll for Tomb Raider IV-VI Remastered (output: winmm456.dll, rename it to winmm.dll).
set -e
cd "$(dirname "$0")"
CXX=x86_64-w64-mingw32-g++-posix
IM=third_party/imgui
SRC="src/main.cpp src/winmm_names.cpp src/winmm_stubs.S src/fonts.S $IM/imgui.cpp $IM/imgui_draw.cpp $IM/imgui_tables.cpp $IM/imgui_widgets.cpp $IM/backends/imgui_impl_opengl3.cpp $IM/backends/imgui_impl_win32.cpp"
$CXX -O2 -shared -std=c++17 -DTR456 -Isrc -I$IM -I$IM/backends -DIMGUI_IMPL_OPENGL_LOADER_IMGL3W $SRC src/winmm.def \
  -o winmm456.dll -static -static-libgcc -static-libstdc++ -lopengl32 -lgdi32 -ldwmapi -s
