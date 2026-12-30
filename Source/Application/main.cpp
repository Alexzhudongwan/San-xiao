// ============================================================================
// Home Coming: Candy Master — Win32 入口点
// ============================================================================

#include "cocos2d.h"
#include "GameScene.h"

class AppDelegate : public cocos2d::Application {
public:
    bool applicationDidFinishLaunching() override {
        auto director = cocos2d::Director::getInstance();
        auto glview   = director->getOpenGLView();

        if (glview == nullptr) {
            // 创建竖屏窗口：棋盘9×72=648宽，8×72=576高，加顶部UI 120px
            glview = cocos2d::GLViewImpl::createWithRect(
                "Home Coming: Candy Master",
                cocos2d::Rect(0, 0, 720, 960),
                1.0f
            );
            director->setOpenGLView(glview);
        }

        director->setDisplayStats(false);

        // 创建并运行游戏场景
        auto scene = GameScene::create();
        if (scene != nullptr) {
            director->runWithScene(scene);
        }
        return true;
    }

    void applicationDidEnterBackground() override {}
    void applicationWillEnterForeground() override {}
};

int WINAPI WinMain(_In_ HINSTANCE hInstance,
                    _In_opt_ HINSTANCE hPrevInstance,
                    _In_ LPSTR lpCmdLine,
                    _In_ int nCmdShow)
{
    (void)hPrevInstance; (void)lpCmdLine; (void)nCmdShow; (void)hInstance;
    AppDelegate app;
    return cocos2d::Application::getInstance()->run();
}
