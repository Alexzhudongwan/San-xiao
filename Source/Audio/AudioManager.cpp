// ============================================================================
// Home Coming: Candy Master — 音频管理器 实现
// ============================================================================

#include "AudioManager.h"
#include "audio/include/AudioEngine.h"

// 静态成员初始化
int  AudioManager::m_bgmId    = -1;
bool AudioManager::m_preloaded = false;

// 资源路径前缀
static const char* AUDIO_DIR = "audio/";

// ============================================================================
// 内部辅助
// ============================================================================

void AudioManager::playSfx(const std::string& path) {
    if (path.empty()) return;
    cocos2d::AudioEngine::play2d(path);
}

// ============================================================================
// 预加载
// ============================================================================

void AudioManager::preloadAll() {
    if (m_preloaded) return;

    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "bgm_gameplay.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_swap_valid.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_swap_invalid.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_match_3.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_match_4.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_match_5.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_rocket.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_bomb.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_propeller.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_rainbow.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_obstacle_destroy.ogg");
    cocos2d::AudioEngine::preload(std::string(AUDIO_DIR) + "sfx_win.ogg");

    m_preloaded = true;
}

// ============================================================================
// BGM
// ============================================================================

void AudioManager::playBgm() {
    stopBgm();
    m_bgmId = cocos2d::AudioEngine::play2d(
        std::string(AUDIO_DIR) + "bgm_gameplay.ogg", true);
}

void AudioManager::stopBgm() {
    if (m_bgmId >= 0) {
        cocos2d::AudioEngine::stop(m_bgmId);
        m_bgmId = -1;
    }
}

// ============================================================================
// 交换音效
// ============================================================================

void AudioManager::playSwapValid() {
    playSfx(std::string(AUDIO_DIR) + "sfx_swap_valid.ogg");
}

void AudioManager::playSwapInvalid() {
    playSfx(std::string(AUDIO_DIR) + "sfx_swap_invalid.ogg");
}

// ============================================================================
// 匹配音效
// ============================================================================

void AudioManager::playMatch(int comboCount) {
    if (comboCount <= 3)      playMatch3();
    else if (comboCount == 4) playMatch4();
    else                      playMatch5();
}

void AudioManager::playMatch3() {
    playSfx(std::string(AUDIO_DIR) + "sfx_match_3.ogg");
}

void AudioManager::playMatch4() {
    playSfx(std::string(AUDIO_DIR) + "sfx_match_4.ogg");
}

void AudioManager::playMatch5() {
    playSfx(std::string(AUDIO_DIR) + "sfx_match_5.ogg");
}

// ============================================================================
// 道具音效
// ============================================================================

void AudioManager::playRocket() {
    playSfx(std::string(AUDIO_DIR) + "sfx_rocket.ogg");
}

void AudioManager::playBomb() {
    playSfx(std::string(AUDIO_DIR) + "sfx_bomb.ogg");
}

void AudioManager::playPropeller() {
    playSfx(std::string(AUDIO_DIR) + "sfx_propeller.ogg");
}

void AudioManager::playRainbow() {
    playSfx(std::string(AUDIO_DIR) + "sfx_rainbow.ogg");
}

// ============================================================================
// 行李箱 + 通关
// ============================================================================

void AudioManager::playObstacleDestroy() {
    playSfx(std::string(AUDIO_DIR) + "sfx_obstacle_destroy.ogg");
}

void AudioManager::playWin() {
    stopBgm();
    playSfx(std::string(AUDIO_DIR) + "sfx_win.mp3");
}
