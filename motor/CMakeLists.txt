cmake_minimum_required(VERSION 3.16)
project(LunaNightsVita C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Codigo nativo (AOT) generado con vsaot a partir de TU game.vsd: build/aot_gen. Opcional; sin el, todo se interpreta.
option(VS_AOT "Compilar los scripts del juego a codigo nativo (build/aot_gen)" OFF)
set(VS_AOT_DIR "${CMAKE_SOURCE_DIR}/../build/aot_gen" CACHE PATH "Carpeta con el codigo AOT generado por vsaot")
set(AOT_DIR ${VS_AOT_DIR})
# Solo herramientas de PC (vsconv, vsaot, vsdinfo), sin el runner de PC ni SDL2: lo usa tools/build_aot_vpk.sh
option(VS_TOOLS_ONLY "Compilar solo las herramientas de PC" OFF)
set(AOT_SRC "")
if(VS_AOT AND EXISTS ${AOT_DIR}/aot_table.cpp)
    file(GLOB AOT_SRC ${AOT_DIR}/aot_*.cpp)
    set_source_files_properties(${AOT_SRC} PROPERTIES COMPILE_OPTIONS "-fno-exceptions;-Wno-unused-label;-Wno-unused-variable;-Wno-unused-but-set-variable")
    # Vita: el codigo AOT es enorme (34 MB) y la cache de instrucciones de la Cortex-A9 es de 32 KB: scripts como
    # nme_v_demon_script ocupaban 107 KB con -O3 y se ejecutan en cada trampa/enemigo y frame. -Os reduce su tamano.
    # 2026-11-19: con -Os el codigo baja de 36 a 21 MB. El cuelgue al probarlo resulto ser el bloqueo de archivos del
    # agente (con -O3 tambien se colgaba hasta reiniciar la Vita), asi que falta medirlo bien. Por defecto -O3.
    option(VS_AOT_OS "AOT con -Os en la Vita (pendiente de medir)" OFF)
    if(VITA AND VS_AOT_OS)
        set_property(SOURCE ${AOT_SRC} APPEND PROPERTY COMPILE_OPTIONS "-Os")
    endif()
    message(STATUS "AOT: ${AOT_DIR}")
endif()

set(CORE_SRC
    src/vsd.cpp src/vm.cpp src/runtime.cpp
    src/fn_core.cpp src/fn_draw.cpp src/fn_audio.cpp src/particles.cpp
    src/gfx.cpp src/audio.cpp src/bgio.cpp
    src/carga.cpp src/convert.cpp src/convert_vsd.cpp src/stbimpl.cpp src/debugtour.cpp src/lang.cpp src/bossrush.cpp src/logros.cpp src/vaot.cpp
    src/yyc.cpp src/fn_momo.cpp src/fn_gms1.cpp src/fn_gms2.cpp src/fn_luna.cpp)

# logica del juego traducida de x86 a C (tools/mixta/xlpe.py): deriva del juego, solo en work/
option(VS_DIRECTO "Logica con el traductor directo x86 -> ARM (tools/directo) en vez de la de gcc" OFF)
if(VS_DIRECTO)   # la VPK traduce el .exe en la consola (tools/directo/traduce.c): no hace falta nada del juego para compilar
    enable_language(ASM)
    set(T ${CMAKE_SOURCE_DIR}/../tools/directo)
    set(P ${CMAKE_BINARY_DIR}/puente.c)
    add_custom_command(OUTPUT ${P} COMMAND python ${T}/genpuente.py ${P}
        DEPENDS ${T}/genpuente.py ${T}/listas/funciones.tsv ${T}/listas/nat.txt ${T}/emit.c ${T}/x86dec.c ${T}/traduce.c src/yyc.cpp ${CMAKE_SOURCE_DIR}/../tools/mixta/rapidas.py VERBATIM)
    set(XL_SRC ${P} ${T}/dasm.S ${T}/dslow.c ${T}/directo_rt.c ${T}/traduce.c ${T}/emit.c ${T}/x86dec.c)
    add_compile_definitions(VS_DIRECTO X86_DELTA_RW)
    include_directories(${T} src)
else()
    file(GLOB XL_SRC ${CMAKE_SOURCE_DIR}/../work/mixta/gen/xl_*.c)
endif()
add_library(logica STATIC ${XL_SRC})
target_include_directories(logica PRIVATE src)
if(VITA)   # -marm: en Thumb las funciones enormes no alcanzan sus saltos; sin vectorizar: NEON descarta los denormales
    target_compile_options(logica PRIVATE -O2 -DXL_NOCHECK -w -fno-tree-vectorize -fno-strict-aliasing)
    if(NOT VS_DIRECTO)
        target_compile_options(logica PRIVATE -marm)
    endif()
else()
    target_compile_options(logica PRIVATE -O1 -w -fno-strict-aliasing)
endif()

# vsdinfo: herramienta de volcado (sin dependencias)
if(NOT VITA)
    add_executable(vsdinfo src/vsd.cpp tools/vsdinfo.cpp)
    add_executable(vsaot src/vsd.cpp tools/vsaot.cpp)
    target_include_directories(vsaot PRIVATE src)
    add_executable(vsconv src/convert.cpp src/convert_vsd.cpp src/stbimpl.cpp tools/vsconv.cpp)
    target_include_directories(vsconv PRIVATE src)
    target_link_libraries(vsconv PRIVATE z)
    target_include_directories(vsdinfo PRIVATE src)
    add_executable(vsaudio tools/vsaudio.cpp)
    target_link_libraries(vsaudio PRIVATE vorbisenc vorbis ogg)
endif()

if(VITA)
    include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
    set(VITA_APP_NAME "Touhou Luna Nights")
    set(VITA_TITLEID "LUNA00001")          # el de jugar
    set(VITA_TITLEID_PRUEBAS "LUNA00002")  # el de pruebas: otro icono, mismos datos y partidas (ux0:data/lunanights)
    set(VITA_VERSION "01.00")
    add_executable(vsvita ${CORE_SRC} ${AOT_SRC} src/main_vita.cpp)
    if(AOT_SRC)
        target_compile_definitions(vsvita PRIVATE VS_HAVE_AOT)
        target_include_directories(vsvita PRIVATE ${AOT_DIR})
    endif()
    target_include_directories(vsvita PRIVATE src)
    # el runtime registra las funciones con constructores estaticos: no descartar objetos
    target_compile_options(vsvita PRIVATE -O3 -Wall -Wno-unused-function -fno-fast-math -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables)   # sin tablas de desenrollado: vita-elf-create (SDK 2026-08) se cae con mas de ~4958 entradas .ARM.exidx
    # vita-elf-create pone ~4 KB de datos suyos entre el codigo y los datos (alineados a 64 KB): si el codigo acaba justo antes de ese
    # limite no caben, y falla o se cae (0xC0000005) segun el tamano del programa. El script de enlazado del SDK deja reservar el hueco.
    target_link_options(vsvita PRIVATE -Wl,--defsym=__sce_headroom=0x2000 -Wl,--wrap=shark_compile_shader_extended)   # wrap: main_vita.cpp mide cada shader compilado
    target_link_libraries(vsvita PRIVATE logica
        vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub
        vorbisfile vorbis ogg z
        SceKernelDmacMgr_stub SceCommonDialog_stub SceGxm_stub SceDisplay_stub SceSysmodule_stub SceAppMgr_stub
        SceCtrl_stub SceTouch_stub ScePvf_stub SceAudio_stub ScePower_stub SceRtc_stub SceLibKernel_stub SceIofilemgr_stub
        pthread m c)
    vita_create_self(eboot.bin vsvita UNSAFE)
    # Icono, LiveArea y pantalla de carga: el arte de vita/arte (es del juego, ver su LEEME.txt), o el de vita/sce_sys_personal si existe (fuera de git)
    set(SCE_ART ${CMAKE_SOURCE_DIR}/vita/sce_sys_personal)
    if(NOT EXISTS ${SCE_ART}/icon0.png)
        set(SCE_ART ${CMAKE_SOURCE_DIR}/vita/arte)
    endif()
    set(FICHA)
    if(EXISTS ${SCE_ART}/controles.png AND EXISTS ${SCE_ART}/controles_txt.png)   # ficha de controles del menu del juego (960x544)
        set(FICHA FILE ${SCE_ART}/controles.png controles.png FILE ${SCE_ART}/controles_txt.png controles_txt.png)
    endif()
    if(EXISTS ${SCE_ART}/carga.png)   # imagen de la pantalla de carga (960x544); sin ella, un degradado
        list(APPEND FICHA FILE ${SCE_ART}/carga.png carga.png)
    endif()
    # letras libres (OFL) dentro del VPK, con sus licencias (sin espacios en el nombre)
    set(LETRAS)
    file(GLOB TTFS ${CMAKE_SOURCE_DIR}/../fuentes/*.ttf)
    foreach(t ${TTFS})
        get_filename_component(n ${t} NAME)
        list(APPEND LETRAS FILE ${t} fuentes/${n})
    endforeach()
    file(GLOB OFLS ${CMAKE_SOURCE_DIR}/../fuentes/licencias/*.txt)
    foreach(t ${OFLS})
        get_filename_component(n ${t} NAME)
        string(REPLACE " " "_" n ${n})
        configure_file(${t} ${CMAKE_BINARY_DIR}/licencias/${n} COPYONLY)
        list(APPEND LETRAS FILE ${CMAKE_BINARY_DIR}/licencias/${n} fuentes/licencias/${n})
    endforeach()
    # Dos VPK con el mismo eboot.bin: vsvita.vpk es el de jugar; vspruebas.vpk lleva pruebas.txt, que activa los archivos de prueba
    # de save/ (recorridos, botones, comparaciones). Title ID distinto: caben los dos en la misma Vita.
    file(WRITE ${CMAKE_BINARY_DIR}/pruebas.txt "1\n")
    set(PACK0 ${VITA_PACK_VPK_FLAGS})   # vita_create_vpk es una macro: va sumando sus opciones de una llamada a la siguiente
    set(SFO0 ${VITA_MKSFOEX_FLAGS})
    if(EXISTS ${SCE_ART}/icon0.png)
        foreach(v vsvita vspruebas)
        set(VITA_PACK_VPK_FLAGS ${PACK0})
        set(VITA_MKSFOEX_FLAGS ${SFO0})
        set(resources)
        set(NOMBRE ${VITA_APP_NAME})
        set(IDENT ${VITA_TITLEID})
        set(MARCA)
        if(v STREQUAL "vspruebas")
            set(NOMBRE "Luna Nights PRUEBAS")
            set(IDENT ${VITA_TITLEID_PRUEBAS})
            set(MARCA FILE ${CMAKE_BINARY_DIR}/pruebas.txt pruebas.txt)
        endif()
        vita_create_vpk(${v}.vpk ${IDENT} eboot.bin VERSION ${VITA_VERSION} NAME ${NOMBRE}
            FILE ${SCE_ART}/icon0.png sce_sys/icon0.png
            FILE ${SCE_ART}/pic0.png sce_sys/pic0.png
            FILE ${SCE_ART}/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
            FILE ${SCE_ART}/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
            FILE ${CMAKE_SOURCE_DIR}/vita/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml ${FICHA} ${LETRAS} ${MARCA})
        endforeach()
    else()
        vita_create_vpk(vsvita.vpk ${VITA_TITLEID} eboot.bin VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME} ${LETRAS})
        set(VITA_PACK_VPK_FLAGS ${PACK0})
        set(VITA_MKSFOEX_FLAGS ${SFO0})
        set(resources)
        vita_create_vpk(vspruebas.vpk ${VITA_TITLEID_PRUEBAS} eboot.bin VERSION ${VITA_VERSION} NAME "Luna Nights PRUEBAS" FILE ${CMAKE_BINARY_DIR}/pruebas.txt pruebas.txt ${LETRAS})
    endif()
elseif(NOT VS_TOOLS_ONLY)
    find_package(SDL2 REQUIRED)
    find_package(OpenGL REQUIRED)
    add_executable(vsrunner ${CORE_SRC} ${AOT_SRC} src/main_pc.cpp src/bot_pc.cpp src/caida_pc.cpp)
    if(AOT_SRC)
        target_compile_definitions(vsrunner PRIVATE VS_HAVE_AOT)
    endif()
    target_include_directories(vsrunner PRIVATE src ${SDL2_INCLUDE_DIRS})
    target_compile_options(vsrunner PRIVATE -O2 -Wall -Wno-unused-function -fno-fast-math)
    target_link_libraries(vsrunner PRIVATE logica ${SDL2_LIBRARIES} OpenGL::GL vorbisfile vorbis ogg z)
    if(WIN32)
        target_link_libraries(vsrunner PRIVATE winmm)
    endif()
    if(WIN32)
        target_link_options(vsrunner PRIVATE -mconsole)
    endif()
endif()
