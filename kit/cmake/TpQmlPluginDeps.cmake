# Bind each static QML plugin object to its typeregistrations file.
#
# qt_add_qml_module writes a plugin .cpp whose constructor keeps
# qml_register_types_* and whose moc-exported qt_static_plugin_* calls the
# metadata function. typeregistrations.cpp is a source of the backing lib, not
# of the plugin, so Ninja will relink a consumer when the backing lib changes
# but will reuse the existing plugin object. An incremental MSVC link of that
# mix has jumped to 0 at process start inside qt_static_plugin_TripPlannerPlugin
# (tst_qml_app). Rebuilding the plugin object when typeregistrations changes
# forces a fresh plugin lib and a correct consumer relink.

function(tp_collect_build_targets out_var dir)
    get_property(_tgts DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
    get_property(_subs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    set(_all ${_tgts})
    foreach(_sub IN LISTS _subs)
        tp_collect_build_targets(_nested "${_sub}")
        list(APPEND _all ${_nested})
    endforeach()
    set(${out_var} "${_all}" PARENT_SCOPE)
endfunction()

function(tp_bind_static_qml_plugin_deps)
    tp_collect_build_targets(_tp_all_targets "${CMAKE_SOURCE_DIR}")
    foreach(_backing IN LISTS _tp_all_targets)
        if(NOT TARGET "${_backing}")
            continue()
        endif()
        get_target_property(_plugin "${_backing}" QT_QML_MODULE_PLUGIN_TARGET)
        if(NOT _plugin OR _plugin STREQUAL "plugin-NOTFOUND" OR NOT TARGET "${_plugin}")
            continue()
        endif()
        if(_plugin STREQUAL "${_backing}")
            continue()
        endif()

        get_target_property(_backing_bin "${_backing}" BINARY_DIR)
        string(TOLOWER "${_backing}_qmltyperegistrations.cpp" _typereg_name)
        set(_typereg "${_backing_bin}/${_typereg_name}")

        get_target_property(_plugin_bin "${_plugin}" BINARY_DIR)
        get_target_property(_srcs "${_plugin}" SOURCES)
        set(_plugin_cpp "")
        foreach(_src IN LISTS _srcs)
            if(_src MATCHES "_in\\.cpp$" OR _src MATCHES "plugin_init")
                continue()
            endif()
            if(_src MATCHES ".+plugin_.+Plugin\\.cpp$")
                set(_plugin_cpp "${_src}")
                break()
            endif()
        endforeach()
        if(NOT _plugin_cpp)
            continue()
        endif()
        if(NOT IS_ABSOLUTE "${_plugin_cpp}")
            set(_plugin_cpp "${_plugin_bin}/${_plugin_cpp}")
        endif()

        set_source_files_properties("${_plugin_cpp}" TARGET_DIRECTORY "${_plugin}"
            PROPERTIES OBJECT_DEPENDS "${_typereg}")
        set_property(TARGET "${_plugin}" APPEND PROPERTY LINK_DEPENDS "${_typereg}")
    endforeach()
endfunction()
