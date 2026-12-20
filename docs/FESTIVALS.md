# 節日

節日期間候選窗自動換上節日的皮膚，過了自己換回原來的。只看裝置當地的日期。macOS、Windows 和配套 App 用同一份規則：核心的 `meowpuut-candidates`（`festival.rs`，C 介面 `mp_cand_festival`）。

| 節日 | 期間 | 皮膚 | id |
|---|---|---|---|
| 聖誕 | 12/10 到 12/27 | `christmas`：平鋪的卡片，上緣有雪，兩隻穿冬裝的貓站在雪上 | `christmas-2026` |
| 跨年 | 12/28 到隔年 1/1 | `home`（回家）：深色的字景，候選列上方是核心的航程（`meowpuut-voyage`） | `home-2027` |

跨年的 id 用新的那一年。其他節日還沒有自己的皮膚，候選窗照平常的樣子。

## 今天穿哪一款

1. `festivalOutfits`（節日自動換裝）開著、當天在表裡、而且它的 id 不在 `festivalsSkipped` 裡：穿節日的皮膚。
2. 否則穿 `candidateSkin`。選了「留著穿」的人，`candidateSkin` 就是 `christmas` 或 `home`，過了節日也穿著。選單的「字景／日常玻璃」換的是這個值，節日那幾天仍穿節日的皮膚。

皮膚在開始打一段新的字時決定。候選窗開著時跨過 0:00，當場不換，下一段才換。

關掉的地方：macOS 候選窗的右鍵選單、Windows 工作列「中／英」的右鍵選單、配套 App 的首頁、衣櫥和設定。「這次不換」把 id 寫進 `festivalsSkipped`，明年同一個節日照常換。

## 程式在哪裡

- 核心：`crates/meowpuut-candidates/src/festival.rs`
- macOS：`Sources/FestivalDay.swift`、`Sources/VoyagePicture.swift`、`Sources/CandidateView.swift`
- Windows：`Windows/UI/CandidateWindow.cpp`（`festivalToday` 起的幾個函式）、`Windows/UI/Voyage.cpp`
- 配套 App：`Companion/src-tauri/src/festivals.rs`、`Companion/src-tauri/src/voyage.rs`、`Companion/src/rooms/flight.ts`

聖誕的圖在 `Resources/Christmas/` 和 `Windows/UI/Assets/christmas_*.png`，從手機鍵盤的聖誕素材縮小而來。

## 節日的日期表

`assets/festivals/festivals.json` 有 24 個節日在 2026 到 2030 年的日期，配套 App 的日曆和成就用它（加上 `Companion/src-tauri/festivals-world.days.json`）。每年一筆 `[第一天, 正日, 最後一天]`。同一個資料夾裡的圖是以前的節日貼圖，已經不用，只留作紀錄。

| 節日 | 第一天 / 正日 / 最後一天 | 依據 |
|---|---|---|
| 春節 | 除夕 / 初一 / 初七 | 農曆（UTC+8）。到初七為止，元宵的前七天從初八開始，兩者不重疊 |
| 元宵 | 正月十五 | 農曆 |
| 端午 | 五月初五 | 農曆 |
| 七夕 | 七月初七 | 農曆 |
| 中秋 | 八月十五 | 農曆 |
| 重陽 | 九月初九 | 農曆 |
| 冬至 | 冬至當天 | 交節時刻換算成 UTC+8 的日期，和農曆的算法一樣 |
| 秋夕 | 八月十四 / 十五 / 十六 | 三天連假，農曆以首爾時區算 |
| 光明節 | 基斯流月 25 日起八天 | 第一天是點第一根蠟燭那晚之後的白天 |
| 開齋節 | 閃瓦魯月 1 日 / 1 日 / 3 日 | 烏姆蓋拉曆（Umm al-Qura）。實際日期看新月，各國可能差一天 |
| 排燈節 | 財神節（Dhanteras）/ 吉祥天女祭（Lakshmi Puja）/ 兄妹節（Bhai Dooj） | Drik Panchang，新德里。各地可能差一天 |
| 灑紅節 | 焚燒霍利卡（Holika Dahan）/ 灑色的那天 | Drik Panchang，新德里 |
| 諾魯孜節 | 法爾瓦爾丁月 1 日 | 春分在德黑蘭時間中午以前就是當天，否則是隔天 |
| 復活節 | 復活節主日 | 西方教會的算法 |
| 潑水節 | 4 月 13 日 / 13 日 / 15 日 | 三天假日 |
| 仲夏節 | 仲夏夜 / 仲夏夜 / 仲夏日 | 仲夏夜是 6 月 19 到 25 日之間的星期五，仲夏日是隔天 |
| 新年、情人節、女兒節、白色情人節、兒童節・鯉魚旗、七夕・短冊、萬聖節、聖誕節 | 1/1、2/14、3/3、3/14、5/5、7/7、10/31、12/25 | 固定日期 |

查核過的來源：香港天文台的農曆與節氣表、hebcal、aladhan（烏姆蓋拉曆）、Drik Panchang、美國海軍天文台的節氣時刻、dallyeok.com（秋夕）。復活節用 computus 算，再對照公開的日期表。

2031 年以後的日期還沒加。
