# Downloads esbuild, the program that makes the page smaller. It sets ESBUILD to its path.
#
# To use a newer version, change the version and the hashes. The hashes are in "integrity" at
# https://registry.npmjs.org/@esbuild/linux-x64/<version>, but as base64.

set(ESBUILD_VERSION 0.28.2)
set(ESBUILD_HASH_linux-x64
    e314d9af5154992a105b85c85a68addedcd0ad44d933e3773f45d5f3144e298179d177c8ef178ef74fb56d9bcdc3122e7d0f610d0551247e588603d517c03f1d)
set(ESBUILD_HASH_linux-arm64
    a56e000b43f78adf1cedda3d315338a79d45cc7cdd33f4d9adeaeeae045c1c9d964dad55435088ab5f319dc7e9049c38a23922659aca5b6c8805604ff768fa52)
set(ESBUILD_HASH_darwin-x64
    baaeacb885983f7eeacc675d04a3f0e501103e2e8788b1ac3bb5269297f2698350dc3fab37ac3a59fc07fa7baa7065d6bdac06c31384ae83b86069c587de5acf)
set(ESBUILD_HASH_darwin-arm64
    9f82aa90e42badac4725c82333546fc1b8a07d028828956933bc69f8ab318b2512ad17485e7b7bdd586b3c0c747d5e388607e62152a3c4c37d275b798f249593)
set(ESBUILD_HASH_win32-x64
    e5e6e9c6bde758cceb2ffae7508ef9e4992e79ed1b1cbfc6ab459317d96f729bfbdf0029e5ebbc31f0548162bd6e15af6638fbc97f1eb5fffcb48f0d7b2ebde6)
set(ESBUILD_HASH_win32-arm64
    3c886112413db8f06579106b404269527ecc06789b6736c6cd858f998df1f98a1583ff79cdb8c1e02c4f3ce43c979b5860ce2631a0ad845f3fd4321f05043259)

# ---- Which computer is this?

if(CMAKE_HOST_WIN32)
    set(ESBUILD_SYSTEM win32)
    set(ESBUILD_FILE esbuild.exe)
elseif(CMAKE_HOST_APPLE)
    set(ESBUILD_SYSTEM darwin)
    set(ESBUILD_FILE bin/esbuild)
else()
    set(ESBUILD_SYSTEM linux)
    set(ESBUILD_FILE bin/esbuild)
endif()

if(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    set(ESBUILD_PACKAGE ${ESBUILD_SYSTEM}-arm64)
else()
    set(ESBUILD_PACKAGE ${ESBUILD_SYSTEM}-x64)
endif()

# ---- Download it, only the first time

set(ESBUILD_FOLDER ${CMAKE_BINARY_DIR}/esbuild-${ESBUILD_VERSION})
set(ESBUILD ${ESBUILD_FOLDER}/package/${ESBUILD_FILE})

if(NOT EXISTS ${ESBUILD})
    set(ESBUILD_ARCHIVE ${ESBUILD_FOLDER}/esbuild.tgz)
    set(ESBUILD_NAME ${ESBUILD_PACKAGE}-${ESBUILD_VERSION}.tgz)
    message(STATUS "Downloading esbuild ${ESBUILD_VERSION}")
    file(
        DOWNLOAD https://registry.npmjs.org/@esbuild/${ESBUILD_PACKAGE}/-/${ESBUILD_NAME}
        ${ESBUILD_ARCHIVE}
        EXPECTED_HASH SHA512=${ESBUILD_HASH_${ESBUILD_PACKAGE}}
        TIMEOUT 120
    )
    file(ARCHIVE_EXTRACT INPUT ${ESBUILD_ARCHIVE} DESTINATION ${ESBUILD_FOLDER})
endif()
