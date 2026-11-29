# CPack evaluates this file once for each generator. Keep generator-specific
# install roots out of the portable TGZ/ZIP bundles.
if(CPACK_GENERATOR STREQUAL "DEB")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/opt/flecha")
endif()
