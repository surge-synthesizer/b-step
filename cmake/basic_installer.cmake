# A basic installer setup.
#
# This cmake file introduces these targets
#  bstep-staged:      moves all the built assets to a well named directory
#  bstep-installer:   depends on bstep-staged, builds an installer
#  bstep-installer-package:   windows only, packages what is already staged

set(BSTEP_PRODUCT_DIR ${CMAKE_BINARY_DIR}/bstep_products)
file(MAKE_DIRECTORY ${BSTEP_PRODUCT_DIR})

add_custom_target(bstep-staged)
add_custom_target(bstep-installer)

set(TARGET_BASE B-Step)

function(bstep_package format)
    get_target_property(output_dir ${TARGET_BASE} RUNTIME_OUTPUT_DIRECTORY)

    if(TARGET ${TARGET_BASE}_${format})
        add_dependencies(bstep-staged ${TARGET_BASE}_${format})
        add_custom_command(
                TARGET bstep-staged
                POST_BUILD
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                COMMAND echo "Installing ${output_dir}/${format} to ${BSTEP_PRODUCT_DIR}"
                COMMAND ${CMAKE_COMMAND} -E copy_directory ${output_dir}/${format}/ ${BSTEP_PRODUCT_DIR}/
        )
    endif()
endfunction()

bstep_package(VST3)
bstep_package(AU)
bstep_package(CLAP)
bstep_package(LV2)
bstep_package(Standalone)

if (WIN32)
    message(STATUS "Including special windows cleanup installer stage")
    add_custom_command(TARGET bstep-staged
            POST_BUILD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMAND ${CMAKE_COMMAND} -E echo "Cleaning up windows goobits"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${BSTEP_PRODUCT_DIR}/${TARGET_BASE}.exp"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${BSTEP_PRODUCT_DIR}/${TARGET_BASE}.a64n.exp"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${BSTEP_PRODUCT_DIR}/${TARGET_BASE}.ilk"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${BSTEP_PRODUCT_DIR}/${TARGET_BASE}.lib"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${BSTEP_PRODUCT_DIR}/${TARGET_BASE}.pdb"
            )
endif ()

add_dependencies(bstep-installer bstep-staged)

set(BSTEP_PACKAGE_TARGETS bstep-installer)
if (WIN32)
    # bstep-installer restages, which would overwrite the files ci has signed
    add_custom_target(bstep-installer-package)
    list(APPEND BSTEP_PACKAGE_TARGETS bstep-installer-package)
endif ()

foreach (PKG ${BSTEP_PACKAGE_TARGETS})
    add_custom_command(
            TARGET ${PKG}
            POST_BUILD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/LICENSE-agpl3 ${BSTEP_PRODUCT_DIR}/LICENSE
    )
endforeach ()

if (NOT DEFINED BSTEP_BUILD_VERSION)
    string(TIMESTAMP BSTEP_DATE "%Y-%m-%d")
    set(BSTEP_BUILD_VERSION "${BSTEP_DATE}-${GIT_COMMIT_HASH}")
endif()

message(STATUS "BSTEP_BUILD_VERSION = ${BSTEP_BUILD_VERSION}")

set(BSTEP_BASE b-step-${CMAKE_SYSTEM_NAME}${BSTEP_EXTRA_ZIP_NAME}-${BSTEP_BUILD_VERSION})
set(BSTEP_ZIP ${BSTEP_BASE}.zip)
message(STATUS "Zip File Name is ${BSTEP_ZIP}")

if (APPLE)
    message(STATUS "Configuring for mac installer")
    add_custom_command(
            TARGET bstep-installer
            POST_BUILD
            USES_TERMINAL
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMAND ${CMAKE_COMMAND} -E make_directory installer
            COMMAND ${CMAKE_SOURCE_DIR}/libs/sst/sst-plugininfra/scripts/installer_mac/make_installer.sh "B-Step" ${BSTEP_PRODUCT_DIR} ${CMAKE_SOURCE_DIR}/resources/installer_mac ${CMAKE_BINARY_DIR}/installer "${BSTEP_BUILD_VERSION}"
    )
elseif (WIN32)
    message(STATUS "Configuring for win installer")
    foreach (PKG ${BSTEP_PACKAGE_TARGETS})
        add_custom_command(
            TARGET ${PKG}
            POST_BUILD
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMAND ${CMAKE_COMMAND} -E make_directory installer
            COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/resources/installer/ZipReadmeWindows.txt ${BSTEP_PRODUCT_DIR}/Readme.txt
            COMMAND 7z a -r installer/${BSTEP_ZIP} ${BSTEP_PRODUCT_DIR}/
            COMMAND ${CMAKE_COMMAND} -E echo "ZIP Installer in: installer/${BSTEP_ZIP}"
        )
        if (TARGET innosetup::compiler)
            add_dependencies(${PKG} innosetup::compiler)
            # the ID is what makes an upgrade replace older installs
            add_custom_command(
                    TARGET ${PKG}
                    POST_BUILD
                    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                    COMMAND ${CMAKE_COMMAND} -E make_directory installer
                    COMMAND innosetup::compiler
                    /O"${CMAKE_BINARY_DIR}/installer" /F"${BSTEP_BASE}" /DName="${TARGET_BASE}"
                    /DNameCondensed="${TARGET_BASE}" /DVersion="${GIT_COMMIT_HASH}"
                    /DID="9F829DB2-70CC-4FF0-8806-36A5C6C9E95C"
                    /DCLAP /DVST3 /DSA
                    /DIcon="${CMAKE_SOURCE_DIR}/resources/installer_win/bstep.ico"
                    /DArch=$<TARGET_PROPERTY:innosetup::compiler,ARCH_ID>
                    /DLicense="${CMAKE_SOURCE_DIR}/LICENSE-agpl3"
                    /DStagedAssets="${BSTEP_PRODUCT_DIR}" "$<TARGET_PROPERTY:innosetup::compiler,INSTALL_SCRIPT>"
            )
        endif()
    endforeach ()
else ()
    message(STATUS "Basic Installer: Target is installer/${BSTEP_ZIP}")
    add_custom_command(
            TARGET bstep-installer
            POST_BUILD
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMAND ${CMAKE_COMMAND} -E make_directory installer
            COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/resources/installer_linux/install-to-home.sh ${BSTEP_PRODUCT_DIR}/
            COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/resources/installer/ZipReadmeLinux.txt ${BSTEP_PRODUCT_DIR}/Readme.txt
            COMMAND ${CMAKE_COMMAND} -E tar cvf installer/${BSTEP_ZIP} --format=zip ${BSTEP_PRODUCT_DIR}/
            COMMAND ${CMAKE_COMMAND} -E echo "Installer in: installer/${BSTEP_ZIP}")

    add_custom_command(
            TARGET bstep-installer
            POST_BUILD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            USES_TERMINAL
            COMMAND ${CMAKE_COMMAND} -E env DEB_BASE_VERSION=${CMAKE_PROJECT_VERSION_MAJOR}.${CMAKE_PROJECT_VERSION_MINOR}.${CMAKE_PROJECT_VERSION_PATCH}
                scripts/installer_linux/make_deb.sh ${BSTEP_PRODUCT_DIR} ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/installer "${BSTEP_BUILD_VERSION}" "${BSTEP_EXTRA_ZIP_NAME}"
    )
endif ()
