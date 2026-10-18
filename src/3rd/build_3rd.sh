
# ---------------------------------------------------------------------------
# relationship: 3rd build script

set -e

ROOT_DIR=$(cd $(dirname $0); pwd)

# relation directory
DEP3RD_DIR=${ROOT_DIR}
# install directory
INSTALL_DIR=${DEP3RD_DIR}/../lib_3rd
# objs directory
objs3rd_path=${DEP3RD_DIR}/objs

echo ${ROOT_DIR}

cd ${DEP3RD_DIR}

mkdir -p $objs3rd_path

# ---------------------------------------------------------------------------
# Platform detection
# ---------------------------------------------------------------------------
UNAME=$(uname)
PLATFORM_T="linux"
if [[ "$UNAME" == MINGW* ]]; then
    PLATFORM_T="mingw"
elif [[ "$UNAME" == Linux* ]]; then
    PLATFORM_T="linux"
else
    echo "unknown platform: $UNAME"
    exit 1
fi
echo "Platform: $PLATFORM_T"

# ---------------------------------------------------------------------------
# Build configuration
# ---------------------------------------------------------------------------
BUILD_ALL=false
BUILD_GTEST=false
BUILD_OPENSSL=false
BUILD_LIBZ=false
BUILD_SDPTRANSFORM=false
BUILD_SRTP=false
BUILD_OPUS=false
BUILD_X264=false
BUILD_AAC=false
BUILD_FFMPEG=false
BUILD_LIBUV=false
BUILD_LIBMPEG=false
BUILD_LIBFLV=false
BUILD_BZIP2=false
BUILD_BOOST=false

# parse command line arguments
while [[ $# -gt 0 ]]; do
    case "$1" in
        --help|-h)
            echo "Usage: $0 [options] [libraries...]"
            echo ""
            echo "Options:"
            echo "  -h, --help          Show this help message"
            echo ""
            echo "Libraries (can specify multiple):"
            echo "  gtest               Build Google Test"
            echo "  openssl              Build OpenSSL"
            echo "  zlib                Build zlib"
            echo "  sdptransform         Build libsdptransform"
            echo "  srtp                Build libsrtp"
            echo "  opus                Build opus"
            echo "  x264                Build x264"
            echo "  aac                  Build fdk-aac"
            echo "  ffmpeg               Build FFmpeg"
            echo "  libuv                Build libuv"
            echo "  libmpeg              Build libmpeg"
            echo "  libflv               Build libflv"
            echo "  bzip2                Build bzip2"
            echo "  boost                Build boost"
            echo ""
            echo "Examples:"
            echo "  $0 gtest openssl ffmpeg"
            echo "  $0 --all"
            echo "  $0 --skip boost"
            exit 0
            ;;
        --all)
            BUILD_ALL=true
            shift
            ;;
        --skip)
            SKIP_LIBS="$2"
            shift 2
            ;;
        gtest)
            BUILD_ALL=false
            BUILD_GTEST=true
            shift
            ;;
        openssl)
            BUILD_ALL=false
            BUILD_OPENSSL=true
            shift
            ;;
        zlib)
            BUILD_ALL=false
            BUILD_LIBZ=true
            shift
            ;;
        sdptransform)
            BUILD_ALL=false
            BUILD_SDPTRANSFORM=true
            shift
            ;;
        srtp)
            BUILD_ALL=false
            BUILD_SRTP=true
            shift
            ;;
        opus)
            BUILD_ALL=false
            BUILD_OPUS=true
            shift
            ;;
        x264)
            BUILD_ALL=false
            BUILD_X264=true
            shift
            ;;
        aac)
            BUILD_ALL=false
            BUILD_AAC=true
            shift
            ;;
        ffmpeg)
            BUILD_ALL=false
            BUILD_FFMPEG=true
            shift
            ;;
        libuv)
            BUILD_ALL=false
            BUILD_LIBUV=true
            shift
            ;;
        libmpeg)
            BUILD_ALL=false
            BUILD_LIBMPEG=true
            shift
            ;;
        libflv)
            BUILD_ALL=false
            BUILD_LIBFLV=true
            shift
            ;;
        bzip2)
            BUILD_ALL=false
            BUILD_BZIP2=true
            shift
            ;;
        boost)
            BUILD_ALL=false
            BUILD_BOOST=true
            shift
            ;;
        *)
            echo "Unknown option: $1"
            echo "Use --help for usage"
            exit 1
            ;;
    esac
done

# display build configuration
echo "=========================================="
echo "Build Configuration:"
echo "=========================================="
if [ "$BUILD_ALL" = true ]; then
    echo "Build all libraries"
else
    echo "Build selected libraries:"
    [ "$BUILD_GTEST" = true ] && echo "  - gtest"
    [ "$BUILD_OPENSSL" = true ] && echo "  - openssl"
    [ "$BUILD_LIBZ" = true ] && echo "  - zlib"
    [ "$BUILD_SDPTRANSFORM" = true ] && echo "  - sdptransform"
    [ "$BUILD_SRTP" = true ] && echo "  - srtp"
    [ "$BUILD_OPUS" = true ] && echo "  - opus"
    [ "$BUILD_X264" = true ] && echo "  - x264"
    [ "$BUILD_AAC" = true ] && echo "  - aac"
    [ "$BUILD_FFMPEG" = true ] && echo "  - ffmpeg"
    [ "$BUILD_LIBUV" = true ] && echo "  - libuv"
    [ "$BUILD_LIBMPEG" = true ] && echo "  - libmpeg"
    [ "$BUILD_LIBFLV" = true ] && echo "  - libflv"
    [ "$BUILD_BZIP2" = true ] && echo "  - bzip2"
    [ "$BUILD_BOOST" = true ] && echo "  - boost"
fi
if [ -n "$SKIP_LIBS" ]; then
    echo "Skip libraries: $SKIP_LIBS"
fi
echo "=========================================="


# get the number of CPU cores
cpu_cores=$(nproc)
# Limit the number of cores to 18, and if the number of cores is greater than 2, subtract 2 from it. If the number of cores is less than or equal to 2, set it to 0 to avoid negative numbers.
if [ "$cpu_cores" -gt 18 ]; then
    cpu_cores=18
else
    if [ "$cpu_cores" -gt 2 ]; then
        cpu_cores=$((cpu_cores - 2))
    else
        cpu_cores=0  # If the number of cores is less than or equal to 2, set it to 0 to avoid negative numbers.
    fi
fi
# show the number of CPU cores
echo "CPU cores: $cpu_cores"
make_thread_num=$cpu_cores

function func_build_sdptransform(){
  tar_file_name=libsdptransform
  thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
  echo "++++++++++++++++++build_flg_${tar_file_name}"
  rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir}
  cd  ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
  rm -rf ${objs3rd_path}/${tar_file_name}
  mv ${tar_file_name} ${objs3rd_path}/
  cd ${objs3rd_path}/${tar_file_name}
  if [ ! -d "objs" ]; then
    mkdir objs
  else
    rm -rf objs
    mkdir objs
  fi
  cd objs
  cmake -DCMAKE_INSTALL_PREFIX=${thrd_file_install_dir} -G "Unix Makefiles" ..
  make -j${make_thread_num}
  make install
}

function func_build_gtest(){
    tar_file_name=googletest
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name}-1.17.0 ${thrd_file_install_dir}
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}-1.17.0.tar.gz
    cp -rf ${tar_file_name}-1.17.0 ${objs3rd_path}/
    rm -rf ${tar_file_name}-1.17.0
    cd ${objs3rd_path}/${tar_file_name}-1.17.0
    if [ ! -d "build" ]; then
        mkdir build
    else
        rm -rf build
        mkdir build
    fi
    cd build
    cmake -DCMAKE_INSTALL_PREFIX=${thrd_file_install_dir} \
           -DCMAKE_BUILD_TYPE=Release \
           -DBUILD_GMOCK=ON \
           -DCMAKE_CXX_FLAGS="-std=c++11" \
           -G "Unix Makefiles" \
           ..
    make -j${make_thread_num}
    make install
}

function func_build_openssl(){
    tar_file_name=openssl
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir}
    cd ${DEP3RD_DIR} && tar -xzf openssl-1.1.1.tar.gz
    rm -rf ${objs3rd_path}/${tar_file_name}
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    ./Configure --prefix=${thrd_file_install_dir} no-shared linux-x86_64
    make -j${make_thread_num}
    make install_sw
}

function func_build_srtp(){
    tar_file_name=libsrtp
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_srtp"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf libsrtp.tar.gz
    mv libsrtp/ ${objs3rd_path}/
    cd ${objs3rd_path}/libsrtp
    ./configure --prefix=${thrd_file_install_dir} --enable-openssl --with-openssl-dir=${INSTALL_DIR}/openssl
    make -j${make_thread_num}
    make install
}

function func_build_opus(){
    tar_file_name=opus
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    rm -rf ${objs3rd_path}/opus-1.3.1 ${thrd_file_install_dir}
    cd ${DEP3RD_DIR} && tar -xzf opus-1.3.1.tar.gz
    mv opus-1.3.1/ ${objs3rd_path}/
    cd ${objs3rd_path}/opus-1.3.1
    # ./configure --prefix=${thrd_file_install_dir} --libdir=${thrd_file_install_dir} --disable-asm --enable-static
    ./configure --prefix=${thrd_file_install_dir} --disable-asm --enable-static --enable-shared=no
    # ./configure --prefix=${thrd_file_install_dir} --libdir=${thrd_file_install_dir} --disable-asm --enable-static -with-pic
    make -j${make_thread_num}
    make install
}


function func_build_x264(){
  echo "++++++++++++++++++build_flg_x264"
  rm -rf ${objs3rd_path}/x264-master ${INSTALL_DIR}/x264
  cd ${DEP3RD_DIR} && tar -xzf x264-master.tar.gz
  mv x264-master ${objs3rd_path}
  cd ${objs3rd_path}/x264-master
  ./configure --prefix=${INSTALL_DIR}/x264 --libdir=${INSTALL_DIR}/x264 --disable-asm --enable-static
  make -j${make_thread_num}
  make install
}

function func_build_aac(){
  echo "++++++++++++++++++build_flg_aac"
  rm -rf ${objs3rd_path}/fdk-aac-0.1.6 ${INSTALL_DIR}/fdk_aac
  cd ${DEP3RD_DIR} && tar -xzf fdk-aac-0.1.6.tar.gz
  mv fdk-aac-0.1.6/ ${objs3rd_path}/
  cd ${objs3rd_path}/fdk-aac-0.1.6
  ./configure --prefix=${INSTALL_DIR}/fdk_aac --libdir=${INSTALL_DIR}/fdk_aac --disable-asm --enable-static --disable-shared -with-pic
  make -j${make_thread_num}
  make install
}

function func_build_libzip2(){
  echo "++++++++++++++++++build_flg_libzip2"
  rm -rf ${objs3rd_path}/bzip2-1.0.8  ${INSTALL_DIR}/bzip2
  cd ${DEP3RD_DIR} && tar -xzf bzip2-1.0.8.tar.gz 
  mv bzip2-1.0.8/ ${objs3rd_path}/
  cd ${objs3rd_path}/bzip2-1.0.8
  bzip2INstallDir=${INSTALL_DIR}/bzip2
  pwd
  # ./configure
  sed -i "s/PREFIX=\/usr\/local/PREFIX=$(echo $bzip2INstallDir | sed 's/\//\\\//g')/g" Makefile
  echo "set PREFIX in Makefile to install path [my_cpp_media_server/3rd/output/bzip2]"
  echo "${bzip2INstallDir}"
}


function func_build_libz(){
  echo "++++++++++++++++++build_flg_libz"
  rm -rf ${objs3rd_path}/zlib-1.3 ${INSTALL_DIR}/zlib
  cd ${DEP3RD_DIR} && tar -xzf zlib-1.3.tar.gz
  mv zlib-1.3/ ${objs3rd_path}/
  cd ${objs3rd_path}/zlib-1.3
  ./configure --prefix=${INSTALL_DIR}/zlib
  make -j${make_thread_num}
  make install
}

# --pkg-config=true
function func_build_ffmpeg_4_1(){
    echo "++++++++++++++++++build_flg_ffmpeg"
    rm -rf ${objs3rd_path}/ffmpeg-4.1.11 ${INSTALL_DIR}/ffmpeg
    mkdir -p ${objs3rd_path}/ffmpeg-4.1.11
    cd ${DEP3RD_DIR} && tar -xzf ffmpeg-4.1.11.tar.gz
    mv ffmpeg-4.1.11/ ${objs3rd_path}/ && cd ${objs3rd_path}/ffmpeg-4.1.11
    #export PKG_CONFIG_PATH=${INSTALL_DIR}/x264/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig
    export PKG_CONFIG_PATH=${INSTALL_DIR}/opus/lib/pkgconfig:${INSTALL_DIR}/x264/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig
    echo "export PKG_CONFIG_PATH=${INSTALL_DIR}/opus/lib/pkgconfig:${INSTALL_DIR}/x264/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig"
    ./configure --prefix=${INSTALL_DIR}/ffmpeg \
            --extra-ldflags="-L${INSTALL_DIR}/x264 -L${INSTALL_DIR}/fdk_aac -L${INSTALL_DIR}/opus/lib"\
            --extra-cflags="-I${INSTALL_DIR}/opus/include/opus -I${INSTALL_DIR}/x264/include -I${INSTALL_DIR}/fdk_aac/include -I${INSTALL_DIR}/fdk_aac/include/fdk-aac "\
            --enable-static --disable-asm --disable-avdevice --disable-doc --disable-devices --enable-postproc\
            --disable-devices --disable-securetransport --disable-audiotoolbox --disable-videotoolbox\
            --disable-lzma --disable-filter=coreimage --disable-filter=coreimagesrc\
            --disable-iconv --disable-vaapi --enable-libopus --enable-libfdk-aac \
            --extra-libs="-lm -lpthread -ldl -lopus" --disable-ffplay --enable-pic
    make -j${make_thread_num}
    make install
}


function func_build_libuv(){
    tar_file_name=libuv
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    ./autogen.sh   
    ./configure -h
    ./configure --prefix=${thrd_file_install_dir} --enable-shared=no
    make -j${make_thread_num}
    make install
}

function func_build_libzip2(){
  echo "++++++++++++++++++build_flg_libzip2"
  rm -rf ${objs3rd_path}/bzip2-1.0.8  ${INSTALL_DIR}/bzip2
  cd ${DEP3RD_DIR} && tar -xzf bzip2-1.0.8.tar.gz 
  mv bzip2-1.0.8/ ${objs3rd_path}/
  cd ${objs3rd_path}/bzip2-1.0.8
  bzip2INstallDir=${INSTALL_DIR}/bzip2
  pwd
  # ./configure
  sed -i "s/PREFIX=\/usr\/local/PREFIX=$(echo $bzip2INstallDir | sed 's/\//\\\//g')/g" Makefile
  echo "设置Makefile中的 PREFIX 为安装路径[my_cpp_media_server/3rd/output/bzip2]"
  echo "${bzip2INstallDir}"
  make -j${make_thread_num}
  make install
}


function func_build_ir_libmpeg(){
    tar_file_name=libmpeg
    thrd_file_install_dir=${INSTALL_DIR}/libmpeg
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    cd $tar_file_name
    unset PLATFORM
    make clean && make CFLAGS+=" -DMPEG_FIX_VLC_3_X_PS_SYSTEM_HEADER " -j
    mkdir -p $thrd_file_install_dir/lib
    # output dir depends on OS version (e.g. debug.ubuntu22.04-linux64 / debug.ubuntu24.04-linux64)
    cp ./debug.*/libmpeg.a $thrd_file_install_dir/lib
    cp -rf ./include $thrd_file_install_dir
}

function func_build_ir_libflv(){
    tar_file_name=libflv
    thrd_file_install_dir=${INSTALL_DIR}/libflv
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    cd $tar_file_name
    unset PLATFORM
    make clean && make -j${make_thread_num}
    mkdir -p $thrd_file_install_dir/lib
    # output dir depends on OS version (e.g. debug.ubuntu22.04-linux64 / debug.ubuntu24.04-linux64)
    cp ./debug.*/libflv.a $thrd_file_install_dir/lib
    cp -rf ./include $thrd_file_install_dir
}

function func_build_opus_wingw64(){
    tar_file_name=opus
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    rm -rf ${objs3rd_path}/opus-1.3.1 ${thrd_file_install_dir}
    cd ${DEP3RD_DIR} && tar -xzf opus-1.3.1.tar.gz
    mv opus-1.3.1/ ${objs3rd_path}/
    cd ${objs3rd_path}/opus-1.3.1
    # ./configure --prefix=${thrd_file_install_dir} --libdir=${thrd_file_install_dir} --disable-asm --enable-static
    ./configure --prefix=${thrd_file_install_dir} --disable-asm --enable-static --enable-shared=no --host=x86_64-w64-mingw32
    # ./configure --prefix=${thrd_file_install_dir} --libdir=${thrd_file_install_dir} --disable-asm --enable-static -with-pic
    make -j${make_thread_num}
    make install
}

function func_build_aac_wingw64(){
  echo "++++++++++++++++++build_flg_aac"
  rm -rf ${objs3rd_path}/fdk-aac-0.1.6 ${INSTALL_DIR}/fdk_aac
  cd ${DEP3RD_DIR} && tar -xzf fdk-aac-0.1.6.tar.gz
  mv fdk-aac-0.1.6/ ${objs3rd_path}/
  cd ${objs3rd_path}/fdk-aac-0.1.6
  ./configure --prefix=${INSTALL_DIR}/fdk_aac --libdir=${INSTALL_DIR}/fdk_aac --disable-asm --enable-static --disable-shared -with-pic --host=x86_64-w64-mingw32
  make -j${make_thread_num}
  make install
}

function func_build_x264_wingw64(){
  echo "++++++++++++++++++build_flg_x264"
  rm -rf ${objs3rd_path}/x264-master ${INSTALL_DIR}/x264
  cd ${DEP3RD_DIR} && tar -xzf x264-master.tar.gz
  mv x264-master ${objs3rd_path}
  cd ${objs3rd_path}/x264-master
  ./configure --prefix=${INSTALL_DIR}/x264 --libdir=${INSTALL_DIR}/x264 --disable-asm --enable-static --host=x86_64-w64-mingw32
  make -j${make_thread_num}
  make install
}

# --pkg-config=true
function func_build_ffmpeg_4_1_wingw64(){
  echo "++++++++++++++++++build_flg_ffmpeg"
  rm -rf ${objs3rd_path}/ffmpeg-4.1.11 ${INSTALL_DIR}/ffmpeg
  mkdir -p ${objs3rd_path}/ffmpeg-4.1.11
  cd ${DEP3RD_DIR} && tar -xzf ffmpeg-4.1.11.tar.gz
  mv ffmpeg-4.1.11/ ${objs3rd_path}/ && cd ${objs3rd_path}/ffmpeg-4.1.11
  #export PKG_CONFIG_PATH=${INSTALL_DIR}/x264/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig
  export PKG_CONFIG_PATH=${INSTALL_DIR}/opus/lib/pkgconfig:${INSTALL_DIR}/x264/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig
  echo "export PKG_CONFIG_PATH=${INSTALL_DIR}/opus/lib/pkgconfig:${INSTALL_DIR}/x264/pkgconfig:${INSTALL_DIR}/fdk_aac/pkgconfig"
  ./configure --prefix=${INSTALL_DIR}/ffmpeg \
          --extra-ldflags="-L${INSTALL_DIR}/x264 -L${INSTALL_DIR}/fdk_aac -L${INSTALL_DIR}/opus/lib"\
          --extra-cflags="-I${INSTALL_DIR}/opus/include/opus -I${INSTALL_DIR}/x264/include -I${INSTALL_DIR}/fdk_aac/include -I${INSTALL_DIR}/fdk_aac/include/fdk-aac -Wno-incompatible-pointer-types"\
          --enable-static --disable-shared  --disable-asm --disable-avdevice --disable-doc --disable-devices --enable-postproc \
          --disable-devices --disable-securetransport --disable-audiotoolbox --disable-videotoolbox \
          --disable-lzma --disable-filter=coreimage --disable-filter=coreimagesrc \
          --disable-iconv --disable-vaapi --enable-libopus --enable-libfdk-aac \
          --extra-libs="-lm -lpthread -lopus" --disable-ffplay --enable-pic --enable-cross-compile 
  make -j${make_thread_num}
  make install
}

function func_build_ir_libmpeg_wingw64(){
    tar_file_name=libmpeg
    thrd_file_install_dir=${INSTALL_DIR}/libmpeg
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    cd $tar_file_name
    make clean && make CFLAGS+=" -DMPEG_FIX_VLC_3_X_PS_SYSTEM_HEADER " -j
    # make clean && make CFLAGS+=" -DMPEG_FIX_VLC_3_X_PS_SYSTEM_HEADER " RELEASE=1 -j
    mkdir -p $thrd_file_install_dir/lib
    cp ./debug.msys2-linux64/libmpeg.a $thrd_file_install_dir/lib
    # cp ./release.msys2-linux64/libmpeg.a $thrd_file_install_dir/lib
    cp -rf ./include $thrd_file_install_dir
}

function func_build_ir_libflv_wingw64(){
    tar_file_name=libflv
    thrd_file_install_dir=${INSTALL_DIR}/libflv
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    cd $tar_file_name
    make clean && make -j${make_thread_num}
    mkdir -p $thrd_file_install_dir/lib
    cp ./debug.msys2-linux64/libflv.a $thrd_file_install_dir/lib
    cp -rf ./include $thrd_file_install_dir
}

function func_build_srtp_wingw64(){
    tar_file_name=libsrtp
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_srtp"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf libsrtp.tar.gz
    mv libsrtp/ ${objs3rd_path}/
    cd ${objs3rd_path}/libsrtp
    ./configure --prefix=${thrd_file_install_dir} --enable-openssl --with-openssl-dir=${INSTALL_DIR}/openssl
    make -j${make_thread_num}
    make install
}

function func_build_sdptransform_wingw64(){
  tar_file_name=libsdptransform
  thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
  echo "++++++++++++++++++build_flg_${tar_file_name}"
  rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
  cd  ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz 
  mv ${tar_file_name} ${objs3rd_path}/
  cd ${objs3rd_path}/${tar_file_name}
  if [ ! -d "objs" ]; then
    mkdir objs
  else
    rm -rf objs
    mkdir objs
  fi
  cd objs
  cmake -DCMAKE_INSTALL_PREFIX=${thrd_file_install_dir} -G "Unix Makefiles" ..
  make -j${make_thread_num}
  make install
}

function func_build_gtest_wingw64(){
    tar_file_name=googletest
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} # remove source directory, remove install directory
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}-1.17.0.tar.gz 
    mv ${tar_file_name}-1.17.0 ${objs3rd_path}/ 
    cd ${objs3rd_path}/${tar_file_name}-1.17.0
    if [ ! -d "build" ]; then
        mkdir build
    else
        rm -rf build
        mkdir build
    fi
    cd build
    cmake -DCMAKE_INSTALL_PREFIX=${thrd_file_install_dir} \
           -DCMAKE_BUILD_TYPE=Release \
           -DBUILD_GMOCK=ON \
           -DCMAKE_CXX_FLAGS="-std=c++11" \
           -G "Unix Makefiles" \
           ..
    make -j${make_thread_num}
    make install
}

function func_build_openssl_wingw64(){
    tar_file_name=openssl
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} 
    cd ${DEP3RD_DIR} && tar -xzf openssl-1.1.1.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/ 
    cd ${objs3rd_path}/${tar_file_name}
    ./Configure --prefix=${thrd_file_install_dir} no-shared mingw64
    make CFLAGS+=" -Wno-incompatible-pointer-types " -j 
    make install_sw
}

function func_build_libuv_wingw64(){
    tar_file_name=libuv
    thrd_file_install_dir=${INSTALL_DIR}/${tar_file_name}
    echo "++++++++++++++++++build_flg_${tar_file_name}"
    rm -rf ${objs3rd_path}/${tar_file_name} ${thrd_file_install_dir} 
    cd ${DEP3RD_DIR} && tar -xzf ${tar_file_name}.tar.gz
    mv ${tar_file_name} ${objs3rd_path}/
    cd ${objs3rd_path}/${tar_file_name}
    ./autogen.sh   
    ./configure -h
    ./configure --prefix=${thrd_file_install_dir} --enable-shared=no
    make -j${make_thread_num}
    make install
}

function func_main_build(){

    if [ "$BUILD_ALL" = true ] || [ "$BUILD_GTEST" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"gtest"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_gtest_wingw64
            else
                func_build_gtest
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_OPENSSL" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"openssl"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_openssl_wingw64
            else
                func_build_openssl
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_LIBZ" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"zlib"* ]]; then
            func_build_libz
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_SDPTRANSFORM" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"sdptransform"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_sdptransform_wingw64
            else
                func_build_sdptransform
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_SRTP" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"srtp"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_srtp_wingw64
            else
                func_build_srtp
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_OPUS" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"opus"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_opus_wingw64
            else
                func_build_opus
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_X264" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"x264"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_x264_wingw64
            else
                func_build_x264
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_AAC" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"aac"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_aac_wingw64
            else
                func_build_aac
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_FFMPEG" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"ffmpeg"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_ffmpeg_4_1_wingw64
            else
                func_build_ffmpeg_4_1
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_BZIP2" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"bzip2"* ]]; then
            func_build_libzip2
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_LIBUV" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"libuv"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_libuv_wingw64
            else
                func_build_libuv
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_LIBMPEG" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"libmpeg"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_ir_libmpeg_wingw64
            else
                func_build_ir_libmpeg
            fi
        fi
    fi
    if [ "$BUILD_ALL" = true ] || [ "$BUILD_LIBFLV" = true ]; then
        if [[ ! "$SKIP_LIBS" == *"libflv"* ]]; then
            if [ "$PLATFORM_T" = "mingw" ]; then
                func_build_ir_libflv_wingw64
            else
                func_build_ir_libflv
            fi
        fi
    fi

    echo "success"
}


func_main_build

exit
