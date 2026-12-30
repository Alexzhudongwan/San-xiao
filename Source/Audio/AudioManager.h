// ============================================================================
// Home Coming: Candy Master — 音频管理器
// 封装 Cocos2d-x experimental::AudioEngine，提供全部音效/BGM控制
// ============================================================================

#pragma once

#include <string>

class AudioManager {
public:
    // 禁止实例化（全静态方法）
    AudioManager() = delete;

    // ================================================================
    // 预加载
    // ================================================================
    static void preloadAll();

    // ================================================================
    // BGM
    // ================================================================
    static void playBgm();
    static void stopBgm();

    // ================================================================
    // 交换音效
    // ================================================================
    static void playSwapValid();
    static void playSwapInvalid();

    // ================================================================
    // 匹配音效（3/4/5消自动选择）
    // ================================================================
    static void playMatch(int comboCount);
    static void playMatch3();
    static void playMatch4();
    static void playMatch5();

    // ================================================================
    // 道具音效
    // ================================================================
    static void playRocket();
    static void playBomb();
    static void playPropeller();
    static void playRainbow();

    // ================================================================
    // 行李箱 + 通关
    // ================================================================
    static void playObstacleDestroy();
    static void playWin();

private:
    static void playSfx(const std::string& path);
    static int  m_bgmId;
    static bool m_preloaded;
};
