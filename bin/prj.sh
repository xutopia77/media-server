#!/bin/bash

git_addr_clone_mediadat=http://localhost:13000/xutopia/media-server-data.git
git_addr_clone_media_server_3rd=http://localhost:13000/xutopia/media_server_3rd.git
git_addr_push_media_server_3rd=http://localhost:13000/xutopia/media_server_3rd.git

curDir=`pwd`
prjRootDir=${curDir}/..
srcDir=${prjRootDir}/src
objsDir=${srcDir}/objs
binDir=${prjRootDir}/bin
datInDir=$prjRootDir/bin/data/in
datOutDir=$prjRootDir/bin/data/out

thirdLibDir=${prjRootDir}/objs/output
thirdDir=${prjRootDir}/3rdparty

vue_prj_dir="${prjRootDir}/../media-server-ui"
web_source_dir="${binDir}/data/www"
cfg_dir="${binDir}/data/conf"
cert_dir="${binDir}/data/cert"

show_help() {
    echo
    echo -e "\e[32m************************************************\e[0m"
    echo "usage: $0 [option]"
    echo -e "\e[33m -h: \e[0m"
    echo "    help"
    echo -e "\e[33m pull-dep: \e[0m"
    echo -e "    \e[32m pull media server dependencies \e[0m"
    echo -e "\e[33m push: \e[0m"
    echo -e "    \e[32m push media source data \e[0m"
    echo -e "\e[33m web: \e[0m"
    echo -e "    \e[32m build and package web resources \e[0m"
    echo -e "\e[33m pack: \e[0m"
    echo -e "    \e[32m package media server for release \e[0m"
    echo "     Usage: $0 pack [version]"
    echo "     Examples:"
    echo "       $0 pack           # Package with the version from the VERSION file"
    echo "       $0 pack 2.0.0     # Package with an explicit version"
    echo ""
    echo "     Output: dist/media_server_<version>_linux_x86_64.tar.gz"
    echo ""
    echo "     Package structure:"
    echo "       media_server_<version>/"
    echo "       ├── app                # Main executable"
    echo "       └── data/"
    echo "           ├── www/           # Web frontend"
    echo "           ├── conf/          # Configuration files"
    echo "           └── cert/          # SSL certificates"
    echo -e "\e[32m************************************************\e[0m"
    echo
}

git_pull_depends() {
    mkdir -p $binDir/tmp
    cd $binDir/tmp
    echo "start pull media data"
    git clone $git_addr_clone_mediadat
    echo "start pull media server 3rd"
    git clone $git_addr_clone_media_server_3rd   

    mkdir -p $binDir/data/in $binDir/data/out
    mv $binDir/tmp/media-server-data/* $binDir/data/in/
    rm -rf $binDir/tmp/media_server_3rd/3rd/build_3rd.sh
    mv $binDir/tmp/media_server_3rd/3rd/* $binDir/../src/3rd/
    rm -rf $binDir/tmp
}

git_push_source() {
    push_work_dir=$binDir/tmp_push
    rm -rf $push_work_dir && mkdir -p $push_work_dir
    cd $push_work_dir
    echo "start copy media server 3rd"
    cp -rf $srcDir/3rd $push_work_dir/
    cd $push_work_dir/3rd
    rm -rf objs
    ls
}

build_web() {
    echo "Building web resources..."
    
    if [ ! -d "$vue_prj_dir" ]; then
        echo "Error: Vue project directory not found: $vue_prj_dir"
        exit 1
    fi
    
    cd "$vue_prj_dir"
    
    if [ ! -d "node_modules" ]; then
        echo "node_modules not found, running npm install..."
        npm install
        if [ $? -ne 0 ]; then
            echo "Error: npm install failed"
            exit 1
        fi
    fi
    
    echo "Running npm build..."
    npm run build
    
    if [ ! -d "dist" ]; then
        echo "Error: dist directory not found after build"
        exit 1
    fi
    
    echo "Creating tar.gz archive..."
    tar -czf web_source.tar.gz -C dist .
    
    echo "Copying to target directory..."
    mkdir -p "$web_source_dir"
    
    echo "Extracting archive to target directory..."
    rm -rf "${web_source_dir:?}"/*
    tar -xzf web_source.tar.gz -C "$web_source_dir"
    rm -f web_source.tar.gz
    
    echo "Web resources built and packaged successfully!"
    echo "Output: $web_source_dir"
}

get_os_name() {
    local os_name
    case "$(uname -s)" in
        Linux*)
            os_name="linux"
            ;;
        MINGW*|MSYS*|CYGWIN*)
            os_name="windows"
            ;;
        Darwin*)
            os_name="macos"
            ;;
        *)
            os_name="unknown"
            ;;
    esac
    echo "${os_name}"
}

get_exe_name() {
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            echo "app.exe"
            ;;
        *)
            echo "app"
            ;;
    esac
}

package_release() {
    if [ "$1" = "-h" ] || [ "$1" = "--help" ]; then
        show_help
        return
    fi

    # Default version comes from the repo VERSION file: the same single
    # source CMake bakes into the executable (app -v), so the package name
    # always matches what the binary prints at startup.
    local VERSION=${1:-""}
    if [ -z "${VERSION}" ]; then
        local version_file="${prjRootDir}/VERSION"
        if [ -f "${version_file}" ]; then
            VERSION=$(tr -d '[:space:]' < "${version_file}")
        else
            VERSION="1.0.0"
        fi
    fi
    local OS_NAME=$(get_os_name)
    local EXE_NAME=$(get_exe_name)
    local PACKAGE_NAME="media_server_${VERSION}_${OS_NAME}_x86_64"
    local DIST_DIR="${prjRootDir}/dist"
    local PACKAGE_DIR="${DIST_DIR}/${PACKAGE_NAME}"

    echo "=========================================="
    echo "Media Server Package Script"
    echo "Version: ${VERSION}"
    echo "OS: ${OS_NAME}"
    echo "Package: ${PACKAGE_NAME}"
    echo "=========================================="

    # Clean previous package
    echo "[1/3] Preparing package directory..."
    rm -rf "${DIST_DIR}" && mkdir -p "${DIST_DIR}"
    mkdir -p "${PACKAGE_DIR}/data/www"
    mkdir -p "${PACKAGE_DIR}/data/conf"
    mkdir -p "${PACKAGE_DIR}/data/cert"

    # Copy executable to root directory
    echo "[2/3] Copying executable..."
    if [ -f "${objsDir}/apps/${EXE_NAME}" ]; then
        cp "${objsDir}/apps/${EXE_NAME}" "${PACKAGE_DIR}/"
        strip --strip-all "${PACKAGE_DIR}/${EXE_NAME}"
    else
        echo "Error: app executable not found at ${objsDir}/apps/${EXE_NAME}"
        echo "Please run './run.sh -b all release' first"
        exit 1
    fi

    # Copy resources to data directory
    echo "[3/3] Copying resources..."

    if [ ! -d "${web_source_dir}" ]; then
        echo "Error: Web resources not found at ${web_source_dir}"
        echo "Please run './run.sh web' first to build web resources"
        exit 1
    fi
    cp -r "${web_source_dir}"/* "${PACKAGE_DIR}/data/www/"
    echo "Web files copied."

    if [ ! -d "${cfg_dir}" ]; then
        echo "Error: Config files not found at ${cfg_dir}"
        exit 1
    fi
    cp -r "${cfg_dir}"/* "${PACKAGE_DIR}/data/conf/"
    echo "Config files copied."

    if [ ! -d "${cert_dir}" ]; then
        echo "Error: Certificates not found at ${cert_dir}"
        exit 1
    fi
    cp -r "${cert_dir}"/* "${PACKAGE_DIR}/data/cert/"
    echo "Certificates copied."

    # Create tarball
    echo "Creating tarball..."
    cd "${DIST_DIR}"
    tar -czvf "${PACKAGE_NAME}.tar.gz" "${PACKAGE_NAME}"

    local PACKAGE_SIZE=$(du -h "${PACKAGE_NAME}.tar.gz" | cut -f1)
    
    echo "=========================================="
    echo "Package created successfully!"
    echo "Location: ${DIST_DIR}/${PACKAGE_NAME}.tar.gz"
    echo "Size: ${PACKAGE_SIZE}"
    echo ""
    echo "Package structure:"
    echo "  ${PACKAGE_NAME}/"
    echo "  ├── ${EXE_NAME}"
    echo "  └── data/"
    echo "      ├── www/"
    echo "      ├── conf/"
    echo "      └── cert/"
    echo ""
    echo "To deploy:"
    echo "  tar -xzf ${PACKAGE_NAME}.tar.gz"
    echo "  cd ${PACKAGE_NAME}"
    echo "  ./${EXE_NAME} -c ./data/conf/full.json"
    echo "=========================================="
}

main() {
    local cmd="$1"
    
    case "$cmd" in
        -h|--help|"")
            show_help
            ;;
        pull-dep)
            shift
            git_pull_depends "$@"
            ;;
        push)
            shift
            git_push_source "$@"
            ;;
        web)
            shift
            build_web "$@"
            ;;
        pack)
            shift
            package_release "$@"
            ;;
        *)
            echo "unknown cmd arg: $cmd"
            show_help
            exit 1
            ;;
    esac
}

main "$@"
exit 0
