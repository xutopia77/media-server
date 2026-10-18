#!/bin/bash

curDir=`pwd`
prjRootDir=${curDir}/..
srcDir=${prjRootDir}/src
objsDir=${srcDir}/objs
binDir=${prjRootDir}/bin
datInDir=$prjRootDir/bin/data/in
datOutDir=$prjRootDir/bin/data/out

thirdLibDir=${prjRootDir}/objs/output
thirdDir=${prjRootDir}/3rdparty

FFMPEG=ffmpeg


# get CPU core number
cpu_cores=$(nproc)
# set make thread by cpu cores
if [ "$cpu_cores" -gt 18 ]; then
    cpu_cores=18
else
    if [ "$cpu_cores" -gt 2 ]; then
        cpu_cores=$((cpu_cores - 2))
    else
        cpu_cores=0  #  if cpu core numberless then 2, set to 0,avoid negative number
    fi
fi
make_thread_num=$cpu_cores

UNAME=`uname`
PLATFORM_T="linux"
if [[ "$UNAME" == MINGW* ]]; then
    PLATFORM_T="mingw"
elif [[ "$UNAME" == Linux* ]]; then
    PLATFORM_T="linux"
else
    echo "unknown platform: $UNAME"
    exit
fi

echo "CPU core num: $(nproc), thread num: ${make_thread_num}, uname:$PLATFORM_T"

function fun_build_app_thirdparty(){
    shift
    if [ -z "$1" ] || [ "$1" = "help" ] || [ "$1" = "-h" ] || [ "$1" = "--help" ]; then
        echo -e "\e[32m************************************************\e[0m"
        echo -e "\e[32mBuild third-party libraries\e[0m"
        echo "     Usage: ./run.sh build_3rd [libraries...]"
        echo "     Examples:"
        echo "       ./run.sh build_3rd --all        # Build all libraries"
        echo "       ./run.sh build_3rd gtest        # Build gtest only"
        echo "       ./run.sh build_3rd gtest openssl ffmpeg  # Build specific libraries"
        echo "       ./run.sh build_3rd --skip boost ffmpeg  # Build all except specified libraries"
        echo -e "\e[32m************************************************\e[0m"
        return
    fi
    cd $srcDir/3rd
    ./build_3rd.sh "$@"
}

function fun_pull_thirdparty(){
    shift
    if [ "$1" = "help" ] || [ "$1" = "-h" ]; then
        echo -e "\e[32m************************************************\e[0m"
        echo -e "\e[32mPull third-party libraries from remote repository\e[0m"
        echo "     Usage: ./run.sh pull_3rd"
        echo "     This will clone the repository and update missing library archives."
        echo -e "\e[32m************************************************\e[0m"
        return
    fi
    cd $srcDir/3rd
    ./pull_3rd.sh
}

function fun_build_app_full(){
    shift
    if [ "$1" = "help" ] || [ "$1" = "-h" ]; then
        echo "build app full"
        echo "     Usage: ./run.sh build_full"
        echo "     This will build the media server with third-party libraries."
        return
    fi
    
    # Check if third-party libraries exist (need at least one .tar.gz file)
    local tar_count=$(ls $srcDir/3rd/*.tar.gz 2>/dev/null | wc -l)
    if [ ! -d "$srcDir/3rd" ] || [ "$tar_count" -lt 5 ]; then
        echo "Third-party libraries not found, pulling dependencies..."
        cd $binDir && ./prj.sh pull-dep
        if [ $? -ne 0 ]; then
            echo "Failed to pull dependencies"
            return 1
        fi
    fi
    
    cd $srcDir/3rd && ./build_3rd.sh --all
    fun_build_app
}

# check_3rd_libs: lib_3rd contains build outputs only (not tracked by git),
# so a fresh clone must build third-party libraries before compiling targets.
function check_3rd_libs(){
    local missing=0
    for d in openssl libuv googletest zlib; do
        if [ ! -d "${srcDir}/lib_3rd/${d}" ]; then
            missing=1
            echo -e "\e[33mthird-party lib missing: ${srcDir}/lib_3rd/${d}\e[0m"
        fi
    done
    if [ "$missing" = "1" ]; then
        echo -e "\e[33m************************************************\e[0m"
        echo -e "Third-party libraries are not ready."
        echo -e "Run the following commands first:"
        echo -e "  \e[32m./run.sh pull_3rd\e[0m      # download third-party sources"
        echo -e "  \e[32m./run.sh build_3rd --all\e[0m  # build all third-party libraries"
        echo -e "\e[33m************************************************\e[0m"
        exit 1
    fi
}

function fun_build_app(){
    shift
    if [ "$1" = "help" ] || [ "$1" = "-h" ]; then
        echo "build app"
        echo "     Usage: ./run.sh b"
        echo "     This will build the media server."
        return
    fi

    build_param="debug"
    cmake_args=""
    if [ "$build_param" == "debug" ]; then
        cmake_args="-DAPP_RELEASE=OFF"
        cmake_args="$cmake_args -DENABLE_SANITIZERS=ON"
    else
        cmake_args="-DAPP_RELEASE=ON"   
    fi
    
    mkdir -p $objsDir && cd $objsDir
    cmake $cmake_args -G "Unix Makefiles" ..
    make app -j${make_thread_num}
    cd ./apps && cp ./app $binDir
    sync
}

function func_clean(){
    shift
    if [ "$1" = "help" ] || [ "$1" = "-h" ]; then
        echo "clean media project"
        echo "     Usage: ./run.sh clean"
        echo "     This will clean the media server project."
        return
    fi
    echo "clean media project"
    echo "rm" $objsDir 
    rm -rf $objsDir 
    cd $binDir
    rm -rf ./app
}

function func_make(){
    shift
    build_targ=$1
    build_param=$2

    if [ -z "$build_targ" ] || [ "$build_targ" = "help" ] || [ "$build_targ" = "-h" ]; then
        echo -e "\e[32m************************************************\e[0m"
        echo -e "\e[32mBuild target selection\e[0m"
        echo "     Usage: ./run.sh -b <target> [mode]"
        echo "     Build modes:"
        echo "       ./run.sh -b all          # Build all targets (release mode)"
        echo "       ./run.sh -b all debug     # Build all targets (debug mode)"
        echo "       ./run.sh -b unit_tests debug  # Build unit tests with debug mode"
        echo "     Available targets:"
        echo "       all, app, unit_tests, cmake, clean"
        echo -e "\e[32m************************************************\e[0m"
        cd $srcDir
        mkdir -p objs && cd objs
        cmake -G "Unix Makefiles" ..
        make help
        return
    fi

    # ------------------------------------------------------
    if [ "$build_targ" = "clean" ]; then
        cd $srcDir
        rm -rf objs
        echo "rm -rf $srcDir/objs"
        return
    fi

    # ------------------------------------------------------
    check_3rd_libs

    # ------------------------------------------------------
    if [ "$build_targ" = "all" ]; then
        cd $srcDir
        mkdir -p objs && cd objs
        
        cmake_args=""
        if [ "$build_param" == "debug" ]; then
            cmake_args="-DAPP_RELEASE=OFF"
            cmake_args="$cmake_args -DENABLE_SANITIZERS=ON"
        else
            cmake_args="-DAPP_RELEASE=ON"   
        fi
                
        cmake $cmake_args -G "Unix Makefiles" ..
        make -j${make_thread_num}

        cp $objsDir/apps/app $binDir
        echo "cp app to bin dir success"
        echo "cmake_args: $cmake_args"

        if [ "$build_param" == "release" ]; then
            if [ "$PLATFORM_T" == "linux" ]; then
                cp $binDir/app $binDir/app.nostrip
                strip --strip-all $binDir/app
                echo "strip app"
            else
                cp $binDir/app.exe $binDir/app.nostrip.exe
                strip --strip-all $binDir/app.exe
                echo "strip app"
            fi
        fi
        return
    fi

    # ------------------------------------------------------
    if [ "$build_targ" = "cmake" ]; then
        cd $srcDir
        mkdir -p objs && cd objs
        cmake -G "Unix Makefiles" ..
        return
    fi

    echo "-------------------------build $build_targ ${build_param}"
    # ------------------------------------------------------
    if [ "$build_targ" == "app" ] || [ "$build_targ" == "unit_tests" ]; then
        mkdir -p $objsDir && cd $objsDir
        
        cmake_args=""
        if [ "$build_param" == "debug" ]; then
            cmake_args="-DAPP_RELEASE=OFF"
            cmake_args="$cmake_args -DENABLE_SANITIZERS=ON"
        else
            cmake_args="-DAPP_RELEASE=ON"
        fi
        
        cmake $cmake_args -G "Unix Makefiles" ..
        make $build_targ -j${make_thread_num}

        case "$build_targ" in
            app)
                cp -rf $objsDir/apps/$build_targ $binDir
                ;;
        esac
        return
    fi
}

function func_media_tools(){
    if [ "$2" = "usage" ]; then
        echo "media tools options:"
        echo "    whip | whep | ts2flv_streamer | openssl_srv | app "
        echo "    unit_tests [filter]  # Run unit tests with optional gtest filter"
        echo "    example: $0 $1 whip"
        echo "    example: $0 $1 unit_tests Http*"
        return
    fi
    cmd=$2
    cmdNum=$#

    if [ "$cmd" == "whip" ]; then
        cd $objsDir
        rm -rf $datOutDir/log_media_whip.log $datOutDir/log_media_whip_I.log \
        $datOutDir/rtp_send_video.rtp
        ./whip_srs_demo -i $datInDir/webrtc.ts -o "http://127.0.0.1:1985/rtc/v1/whip/?app=live&stream=1000" \
            -l $datOutDir/log_media_whip.log

    elif [ "$cmd" == "whep" ]; then
        cd $objsDir
        rm -rf $datOutDir/100.ts
        rm -rf $datOutDir/log_media_whep.log $datOutDir/log_media_whep_I.log
        ./whep_srs_demo -i "http://127.0.0.1:1985/rtc/v1/whip-play/?app=live&stream=1000" \
        -o $datOutDir/100.ts -l $datOutDir/log_media_whep.log

    elif [ "$cmd" == "ts2flv_streamer" ]; then
        cd $objsDir
        rm -rf $datOutDir/ts2flv_streamer.flv $datOutDir/log_ts2flv_streamer.log
        ./ts2flv_streamer -i $datInDir/webrtc.ts -l "$datOutDir/log_ts2flv_streamer.log" \
            -o "$datOutDir/ts2flv_streamer.flv"

    elif [ "$cmd" == "openssl_srv" ]; then
        _fileDir=../cfg/certs
        openssl s_server -dtls1_2 -cert $_fileDir/server-cert.pem -key $_fileDir/server-key.pem -accept 18081
    
    elif [ "$cmd" == "app" ]; then
        cd $binDir
        rm -rf $datOutDir/app.log $datOutDir/app_I.log $datOutDir/media_video_srv.h264 \
        $datOutDir/media_audio_srv_opus_blk.bin \
        $datOutDir/rtp_video_h264.rtp
        ./app "$@"
    
    else
        # ./$app "$@"
        # func_usage
        echo "unknown media tools, arg:" "$@"
        # echo "unknown media tools," "$*" ---- "$@"
    fi
}


function func_run_exec(){
    shift
    cmd=$1
    cmdNum=$#

    if [ -z "$cmd" ] || [ "$cmd" = "help" ] || [ "$cmd" = "-h" ]; then
        echo -e "\e[32m************************************************\e[0m"
        echo -e "\e[32mRun app tools\e[0m"
        echo "     Usage: ./run.sh -r <tool> [args...]"
        echo "     Available tools:"
        echo "       ffmpeg_publish  - ffmpeg publish to rtmp"
        echo "       app             - run media server with default conf"
        echo "       unit_tests      - run unit tests, supports all gtest parameters"
        echo "     Examples:"
        echo "       ./run.sh -r unit_tests --gtest_filter=HttpClientServerTest.*"
        echo -e "\e[32m************************************************\e[0m"
        return
    fi

    if [ "$cmd" == "app" ]; then
        cd $binDir
        rm -rf $datOutDir/log_app.log
        ./app
        return
    fi

    if [ "$cmd" == "unit_tests" ]; then
        cd $objsDir/tests
        shift
        ./unit_tests "$@"
        return
    fi

    if [ "$cmd" = "ffmpeg_publish" ]; then
        $FFMPEG -re -i ./data/in/h264.640x352_aac_31s.mp4 -c:v copy -c:a copy -f flv rtmp://127.0.0.1:1935/2001/168168
        return
    fi
}

function fun_run_app(){
    cd $binDir
    rm -rf ./log-app.log ./log-app-I.log
    ./app -c ./data/conf/full.json
}

function func_build_img(){
    # ===============
    # 1 start copy source
    echo "start copy source"
    cd $prjRootDir
    docker_src_app_dir=./docker_src/app
    mkdir -p $docker_src_app_dir
    rm -rf docker_src/app/*

    cp -rf  bin     $docker_src_app_dir
    cp -rf  certs   $docker_src_app_dir
    cp -rf  conf    $docker_src_app_dir
    cp -rf  doc     $docker_src_app_dir
    cp -rf  src     $docker_src_app_dir
    rm -rf  $docker_src_app_dir/src/objs
    rm -rf  $docker_src_app_dir/src/objs
    rm -rf  $docker_src_app_dir/src/3rd/objs
    rm -rf  $docker_src_app_dir/src/lib_3rd
    sync
    echo "start delete no need source"
    cp -rf $docker_src_app_dir/bin $docker_src_app_dir/bin_old
    echo "1 $docker_src_app_dir/bin"
    rm -rf $docker_src_app_dir/bin && mkdir -p $docker_src_app_dir/bin
    echo "2 $docker_src_app_dir/bin"
    cp -rf $docker_src_app_dir/bin_old/run.sh $docker_src_app_dir/bin
    echo "3 $docker_src_app_dir/bin"
    cp -rf $docker_src_app_dir/bin_old/data $docker_src_app_dir/bin/data
    echo "4 $docker_src_app_dir/bin"
    rm -rf $docker_src_app_dir/bin_old
    echo "6 $docker_src_app_dir/bin"
    sync

}

function func_package(){
    shift
    cd $binDir
    ./prj.sh pack "$@"
}

function func_update_compile_json(){
    cd $srcDir
    rm -rf $srcDir/.cache
    cd ./objs
    cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=True -G "Unix Makefiles" ..
    mv ./compile_commands.json .. -f
}

function func_uage(){
    echo 
    echo -e "\e[32m************************************************\e[0m"
    echo "usage: ./run.sh [option]"
    echo -e "\e[33m -h: \e[0m"
    echo "    help"
    echo ""
    echo "Available commands:"
    echo -e "\e[33m b: \e[0m"
    echo "    build app"
    echo -e "\e[33m build_full: \e[0m"
    echo "    build full project"
    echo -e "\e[33m -f: \e[0m"
    echo "    run ffmpeg cmd"
    echo -e "\e[33m -m: \e[0m"
    echo "    run media tools"
    echo -e "\e[33m -b: \e[0m"
    echo "    build targets, use '-b help' for details"
    echo -e "\e[33m clean: \e[0m"
    echo "    clean media project"
    echo -e "\e[33m build_3rd: \e[0m"
    echo "    build third-party libraries, use 'build_3rd --help' for details"
    echo -e "\e[33m pull_3rd: \e[0m"
    echo "    pull third-party libraries from git repository"
    echo -e "\e[33m -r: \e[0m"
    echo "    run app tools, use '-r help' for details"
    echo -e "\e[33m r: \e[0m"
    echo "    run app"
    echo -e "\e[33m pack: \e[0m"
    echo "    package for release, use 'pack -h' for details"
    echo -e "\e[33m web: \e[0m"
    echo "    build web frontend"
    echo -e "\e[33m pull-dep: \e[0m"
    echo "    pull project dependencies"
    echo -e "\e[33m push: \e[0m"
    echo "    push media source data"
    echo -e "\e[33m build_img: \e[0m"
    echo "    build docker image"
    echo -e "\e[33m update_compile_json: \e[0m"
    echo "    update compile json"
    echo ""
    echo -e "\e[36mQuick Start:\e[0m"
    echo "    ./run.sh build_full    # Build a new project from scratch"
    echo -e "\e[32m************************************************\e[0m"
    echo
}

# ---------------------------------------------------------------------------------------
# Command handler using case statement
function func_run_cmd(){
    if [ "$#" -eq 0 ] || [ "$1" = "-h" ]; then
        func_uage
        return
    fi 
    
    cmd=$1
    case "$cmd" in
        b)
            fun_build_app "$@"
            ;;
        build_full)
            fun_build_app_full "$@"
            ;;
        -m)
            func_media_tools "$@"
            ;;
        -b)
            func_make "$@"
            ;;
        clean)
            func_clean "$@"
            ;;
        build_3rd)
            fun_build_app_thirdparty "$@"
            ;;
        pull_3rd)
            fun_pull_thirdparty "$@"
            ;;
        -r)
            func_run_exec "$@"
            ;;
        r)
            fun_run_app "$@"
            ;;
        pack)
            func_package "$@"
            ;;
        web)
            cd $binDir && ./prj.sh web "$@"
            ;;
        pull-dep)
            cd $binDir && ./prj.sh pull-dep "$@"
            ;;
        push)
            cd $binDir && ./prj.sh push "$@"
            ;;
        build_img)
            func_build_img "$@"
            ;;
        update_compile_json)
            func_update_compile_json "$@"
            ;;
        *)
            echo "unknown cmd arg: $0 $@"
            func_uage -h
            exit 1
            ;;
    esac
}

func_run_cmd ${@}
# echo "over"
exit









