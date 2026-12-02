#include "dxvk_options.h"

namespace dxvk {

  DxvkOptions::DxvkOptions(const Config& config) {
    if (env::getEnvVar("DXVK_GPLASYNCCACHE") == "1")
      gplAsyncCache = true;
    else
      gplAsyncCache = config.getOption<bool>("dxvk.gplAsyncCache", false);
    
    if (env::getEnvVar("DXVK_ASYNC") == "0")
      enableAsync = false;
    else
      enableAsync = config.getOption<bool>("dxvk.enableAsync", true);
    
    enableDebugUtils      = config.getOption<bool>    ("dxvk.enableDebugUtils",       false);
    enableStateCache      = config.getOption<bool>    ("dxvk.enableStateCache",       true);
    enableVma             = config.getOption<bool>    ("dxvk.enableVma",
      config.getOption<bool>("dxvk.enableVmaTextures", true));
    vmaBlockSizeMiB       = config.getOption<int32_t> ("dxvk.vmaBlockSizeMiB",        0);
    vmaUploadPool         = config.getOption<bool>    ("dxvk.vmaUploadPool",          true);
    recycleD3d9Uploads    = config.getOption<bool>    ("dxvk.recycleD3d9Uploads",     true);
    mobileGpuTuning       = config.getOption<bool>    ("dxvk.mobileGpuTuning",        true);
    numCompilerThreads    = config.getOption<int32_t> ("dxvk.numCompilerThreads",   -1);
    enableGraphicsPipelineLibrary = config.getOption<Tristate>("dxvk.enableGraphicsPipelineLibrary", Tristate::Auto);
    trackPipelineLifetime = config.getOption<Tristate>("dxvk.trackPipelineLifetime",  Tristate::Auto);
    useRawSsbo            = config.getOption<Tristate>("dxvk.useRawSsbo",             Tristate::Auto);
    hud                   = config.getOption<std::string>("dxvk.hud", "");
    tearFree              = config.getOption<Tristate>("dxvk.tearFree",               Tristate::Auto);
    hideIntegratedGraphics = config.getOption<bool>   ("dxvk.hideIntegratedGraphics", false);
    deviceFilter          = config.getOption<std::string>("dxvk.deviceFilter",        "");
  }

}
