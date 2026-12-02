#include "d3d9_shader.h"

#include "d3d9_caps.h"
#include "d3d9_device.h"
#include "d3d9_util.h"
#include "../util/util_env.h"

namespace dxvk {

  D3D9CommonShader::D3D9CommonShader() {}

  D3D9CommonShader::D3D9CommonShader(
            D3D9DeviceEx*         pDevice,
            VkShaderStageFlagBits ShaderStage,
      const DxvkShaderKey&        Key,
      const DxsoModuleInfo*       pDxsoModuleInfo,
      const void*                 pShaderBytecode,
      const DxsoAnalysisInfo&     AnalysisInfo,
            DxsoModule*           pModule) {
    const uint32_t bytecodeLength = AnalysisInfo.bytecodeByteLength;

    const std::string name = Key.toString();
    Logger::debug(str::format("Compiling shader ", name));
    
    // If requested by the user, dump both the raw DXBC
    // shader and the compiled SPIR-V module to a file.
    const std::string& dumpPath = pDevice->GetOptions()->shaderDumpPath;
    
    if (dumpPath.size() != 0) {
      DxsoReader reader(
        reinterpret_cast<const char*>(pShaderBytecode));

      reader.store(std::ofstream(str::topath(str::format(dumpPath, "/", name, ".dxso").c_str()).c_str(),
        std::ios_base::binary | std::ios_base::trunc), bytecodeLength);

      char comment[2048];
      Com<ID3DBlob> blob;
      HRESULT hr = DisassembleShader(
        pShaderBytecode,
        TRUE,
        comment, 
        &blob);
      
      if (SUCCEEDED(hr)) {
        std::ofstream disassembledOut(str::topath(str::format(dumpPath, "/", name, ".dxso.dis").c_str()).c_str(), std::ios_base::binary | std::ios_base::trunc);
        disassembledOut.write(
          reinterpret_cast<const char*>(blob->GetBufferPointer()),
          blob->GetBufferSize());
      }
    }
    
    // Decide whether we need to create a pass-through
    // geometry shader for vertex shader stream output

    const D3D9ConstantLayout& constantLayout = ShaderStage == VK_SHADER_STAGE_VERTEX_BIT
      ? pDevice->GetVertexConstantLayout()
      : pDevice->GetPixelConstantLayout();
    Translate(ShaderStage, Key, *pDxsoModuleInfo, AnalysisInfo, constantLayout, *pModule);

    if (dumpPath.size() != 0) {
      std::ofstream dumpStream(
        str::topath(str::format(dumpPath, "/", name, ".spv").c_str()).c_str(),
        std::ios_base::binary | std::ios_base::trunc);
      
      m_shader->dump(dumpStream);
    }

    pDevice->GetDXVKDevice()->registerShader(m_shader);
  }


  void D3D9CommonShader::Translate(VkShaderStageFlagBits stage, const DxvkShaderKey& key,
    const DxsoModuleInfo& info, const DxsoAnalysisInfo& analysis,
    const D3D9ConstantLayout& layout, DxsoModule& module) {
    m_shader       = module.compile(info, key.toString(), analysis, layout);
    m_isgn         = module.isgn();
    m_usedSamplers = module.usedSamplers();

    // Shift up these sampler bits so we can just
    // do an or per-draw in the device.
    // We shift by 17 because 16 ps samplers + 1 dmap (tess)
    if (stage == VK_SHADER_STAGE_VERTEX_BIT)
      m_usedSamplers <<= caps::MaxTexturesPS + 1;

    m_usedRTs      = module.usedRTs();

    m_info      = module.info();
    m_meta      = module.meta();
    m_constants = module.constants();
    m_maxDefinedConst = module.maxDefinedConstant();

    m_shader->setShaderKey(key);

  }

#if defined(__arm64ec__) || defined(_M_ARM64EC)
  static DxvkShaderHistory<DxvkShaderKey>& dxsoHistory() {
    static DxvkShaderHistory<DxvkShaderKey> history;
    return history;
  }

  static bool dxsoPrewarmEnabled() {
    static const bool enabled = env::getEnvVar("DXVK_OPT7_ASYNC_DXSO") != "0";
    return enabled;
  }
#endif

  void D3D9ShaderModuleSet::Prewarm(const DxsoModuleInfo& info,
    const D3D9ConstantLayout& vs, const D3D9ConstantLayout& ps) noexcept {
#if defined(__arm64ec__) || defined(_M_ARM64EC)
    try {
      if (!dxsoPrewarmEnabled()) return;
      auto records = dxsoHistory().recent();
      if (records.empty()) return;
      m_prewarm.request([this, info, vs, ps, records = std::move(records)] {
        for (const auto& record : records) {
          if (m_prewarm.stopping()) break;
          try {
            const auto stage = static_cast<VkShaderStageFlagBits>(record->key.type());
            DxsoReader reader(reinterpret_cast<const char*>(record->words.data()));
            DxsoModule module(reader);
            if (module.info().shaderStage() != stage ||
                module.info().majorVersion() > info.options.shaderModel)
              continue;
            auto analysis = module.analyze();
            if (analysis.bytecodeByteLength != record->size()) continue;
            D3D9CommonShader shader;
            shader.Translate(stage, record->key, info, analysis,
              stage == VK_SHADER_STAGE_VERTEX_BIT ? vs : ps, module);
            std::lock_guard<dxvk::mutex> lock(m_mutex);
            if (m_modules.find(record->key) == m_modules.end())
              m_prepared.emplace(record->key, std::move(shader));
          } catch (...) { /* No speculative failure escapes into the API. */ }
        }
      });
    } catch (...) { }
#else
    (void)info; (void)vs; (void)ps;
#endif
  }

  void D3D9ShaderModuleSet::GetShaderModule(
            D3D9DeviceEx*         pDevice,
            D3D9CommonShader*     pShaderModule,
            uint32_t*             pLength,
            VkShaderStageFlagBits ShaderStage,
      const DxsoModuleInfo*       pDxbcModuleInfo,
      const void*                 pShaderBytecode) {
    DxsoReader reader(
      reinterpret_cast<const char*>(pShaderBytecode));

    DxsoModule module(reader);

    if (module.info().majorVersion() > pDxbcModuleInfo->options.shaderModel)
      throw DxvkError("GetShaderModule: Out of range of supported shader model");

    if (module.info().shaderStage() != ShaderStage)
      throw DxvkError("GetShaderModule: Bytecode does not match shader stage");

    DxsoAnalysisInfo info = module.analyze();
    *pLength = info.bytecodeByteLength;

    DxvkShaderKey lookupKey = DxvkShaderKey(
      ShaderStage,
      Sha1Hash::compute(pShaderBytecode, info.bytecodeByteLength));

    bool prepared = false;
    // Use the shader's unique key for the lookup
    { std::unique_lock<dxvk::mutex> lock(m_mutex);
      
      auto entry = m_modules.find(lookupKey);
      if (entry != m_modules.end()) {
        *pShaderModule = entry->second;
        return;
      }
      auto warm = m_prepared.find(lookupKey);
      if (warm != m_prepared.end()) {
        if (pDevice->GetOptions()->shaderDumpPath.empty()) {
          *pShaderModule = std::move(warm->second);
          prepared = true;
        }
        m_prepared.erase(warm);
      }
    }
    
    // This shader has not been compiled yet, so we have to create a
    // new module. This takes a while, so we won't lock the structure.
    if (prepared) {
      Logger::debug(str::format("DXVK Opt7 Async4 DXSO prewarm hit: ", lookupKey.toString()));
      pDevice->GetDXVKDevice()->registerShader(pShaderModule->GetShader());
    } else {
      *pShaderModule = D3D9CommonShader(
        pDevice, ShaderStage, lookupKey,
        pDxbcModuleInfo, pShaderBytecode, info, &module);
    }
#if defined(__arm64ec__) || defined(_M_ARM64EC)
    // Only store bytecode which has passed the original translator.
    if (dxsoPrewarmEnabled()) {
      try { dxsoHistory().remember(lookupKey, pShaderBytecode, info.bytecodeByteLength); }
      catch (...) { }
    }
#endif
    
    // Insert the new module into the lookup table. If another thread
    // has compiled the same shader in the meantime, we should return
    // that object instead and discard the newly created module.
    { std::unique_lock<dxvk::mutex> lock(m_mutex);
      
      m_prepared.erase(lookupKey);
      auto status = m_modules.insert({ lookupKey, *pShaderModule });
      if (!status.second) {
        *pShaderModule = status.first->second;
        return;
      }
    }
  }

}
