<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/header-dark.svg">
  <img src="assets/header-light.svg" width="100%" alt="喵撲 Meowpuut">
</picture>

# 喵撲 Meowpuut

喵撲是注音和拼音輸入法，可以出繁體或簡體。米米莫和莫莫趴在候選列上，在 iPhone、Android 和 Windows 上可以摸牠們。

[官網](https://meowpuut.com/#/meowpuut) · [安裝說明](docs/INSTALL.md) · [使用文件](https://meowpuut.com/docs/) · [回報問題](https://meowpuut.com/#/feedback)

![iPhone 上的喵撲鍵盤，左邊淺色，右邊深色](assets/screenshots/ios-keyboard.png)

## 下載

| 平台 | 需要 | 下載 |
| :-- | :-- | :-- |
| iPhone、iPad | iOS 17 | [App Store](https://apps.apple.com/app/apple-store/id6832432299?pt=129766469&ct=github&mt=8) |
| Mac | macOS 15 | [.dmg](https://github.com/Krysta1ll/Meowpuut/releases/download/macos-sill-26a039/Meowpuut-Sill-26A039-universal.dmg) · [.pkg](https://github.com/Krysta1ll/Meowpuut/releases/download/macos-sill-26a039/Meowpuut-Sill-26A039-universal.pkg) |
| Android | Android 8.0 | [APK](https://meowpuut.com/dl/android/latest) |
| Windows | Windows 10 | [x64](https://github.com/Krysta1ll/Meowpuut/releases/download/windows-porch-26a005/Meowpuut-Porch-26A005-x64.zip) · [Arm64](https://github.com/Krysta1ll/Meowpuut/releases/download/windows-porch-26a005/Meowpuut-Porch-26A005-arm64.zip) |

iPhone 裝好後，到「設定 → 一般 → 鍵盤 → 鍵盤 → 新增鍵盤」加入喵撲。

Mac 版沒有經過 Apple 公證，Windows 版沒有簽署，第一次打開時系統可能會跳警告。怎麼處理寫在[安裝說明](docs/INSTALL.md)裡。舊版和校驗檔在 [Releases](https://github.com/Krysta1ll/Meowpuut/releases)。

## 可以怎麼打

| | 打 | 出來 |
| :-- | :-- | :-- |
| 注音 | ㄋㄧˇㄏㄠˇ | 你好 |
| 注音只打聲母 | ㄋㄏ | 你好 |
| 拼音 | `nihao` | 你好 |
| 拼音只打首字母 | `xkl` | 辛苦了 |
| 拼音夾英文 | `wozaiyongiphone` | 我在用iPhone |
| 中日混打 | `sushi` | 蘇軾、寿司 |

中日混打預設是關的，要用的話到設定裡打開。候選後面有小貓爪的就是日文詞。

長句斷詞，還有一個簡體字對應好幾個繁體字的情況，偶爾會選錯。遇到了可以把你打的拼音或注音貼到 [Issues](https://github.com/Krysta1ll/Meowpuut/issues)，我會照著改。

## 隱私

打字在你的裝置上處理，我收不到你打的字。不用註冊帳號就能打字，沒有廣告，也沒裝分析工具。

更新、喵撲 ID、串門這些功能會連網，各自送出什麼、保存多久，都列在[隱私政策](docs/PRIVACY.md)裡。

## 原始碼和授權

引擎、詞庫和皮膚語言在 [Meowpuut-Core](https://github.com/Krysta1ll/Meowpuut-Core)，MIT 授權。各平台的 App 不開源，這個倉庫只放安裝檔和說明。

這個倉庫以前放過 Mac 和 Windows 版的原始碼，舊提交裡還看得到，照當時的 [MIT](LICENSE) 授權。

米米莫和莫莫的圖、喵撲的名稱和標誌保留所有權利，要用請先問我。詳見 [ASSETS-LICENSE.md](ASSETS-LICENSE.md) 和 [TRADEMARKS.md](TRADEMARKS.md)。
