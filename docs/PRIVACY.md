# 喵撲的隱私政策

最後更新：2026 年 12 月 25 日

喵撲（Meowpuut）是一個鍵盤。這份說明適用於 iOS、iPadOS、macOS、Android 和 Windows 的喵撲。

## 一句話

打字在裝置上處理，我們收不到你打的字。iPhone 和 iPad 可以選擇用自己的 iCloud 同步中文選詞記錄。只有在你綁定喵撲 ID、公開小貓的家、檢舉內容或輸入啟用碼時，下面寫明的資料才會送到我們的主機並存下來。

## 鍵盤看得到什麼，拿它做什麼

- 按鍵只在裝置上用來算出候選字。啟用選詞記憶時，鍵盤會在本機保留已確認的選詞資料。
- 英文候選（iOS、Android）：鍵盤讀游標前的文字，只把正在打的字和它前面最多兩個字（含它們之間的句號、問號）交給本機的喵撲引擎，算出補完、拼字更正和下一個字；算英文候選時，數字、中文和更早的文字不用。只在記憶體裡算，不寫檔、不記錄、不上傳。密碼、電子郵件和網址欄位不給候選。字只有在你點了候選才會換，空白鍵和換行照常輸入，不自動改字。
- 中文候選（iOS、Android）：開始打一個新的詞時，鍵盤會讀游標前面的文字，交給本機的引擎，讓候選字接得上前文。只在記憶體裡算，不寫檔、不記錄、不上傳。
- iOS 的「允許完整取用」可選。自訂按鍵聲、鍵盤震動和 iCloud 選詞同步需要開啟。基本打字和本機選詞記憶可以離線使用。
- iOS 和 Android 的小貓好感度與行旅統計、macOS 和 Windows 的打字紀錄，只在本機記輸入量、日子和互動次數，這些紀錄沒有輸入內容。
- 不用帳號就能打字，喵撲 ID 由你決定要不要綁定。沒有廣告，沒有分析或追蹤工具。除了 Steam 版內含 Valve 的 Steamworks SDK（只用在成就、好友狀態和選用的 Steam 雲端，見下方），沒有第三方的 SDK。

## 存在你裝置上的東西

- **選詞記錄**：依平台記住你確認的選詞、選用次數、常接在一起的詞和點過的表情符號，用來把常用候選排在前面。在設定裡可以關掉「記住選詞」，也可以一次清除。
- **iCloud 選詞同步**：預設關閉。開啟後，中文選詞、讀音、次數和最近選用時間加密存入使用者 Apple 帳號的私人 CloudKit 資料庫，由鍵盤和你的 iCloud 直接同步，我們看不到。需要同時打開「允許完整取用」和選詞記憶。上下文、表情符號和顏文字留在本機。可在喵撲設定關閉同步或清除 iCloud 選詞記錄。
- **Android 選詞記憶**：記住你確認上屏的中文候選及對應讀音和次數。密碼欄和要求停用個人化的欄位不使用這些記錄，也不會新增記錄。
- **自訂詞庫（iOS、Android）**：手動新增的詞和讀音存於本機設定，並依完整讀音顯示候選。可逐筆編輯或刪除，清除選詞記錄後仍會保留。iCloud 選詞同步僅涵蓋前述中文選詞記錄。
- **行旅統計（iOS、Android）**：喵撲 App 的統計頁把貓咪紀錄累加成一份只增不減的帳本，存在這台裝置上：打字的字數總計、有打字的日子（只記是哪一天，用本地的日序號）、當天字量的級距（五級）、當天是哪隻貓在、一天裡的哪個時段、兩隻貓的互動次數與熟度；旅程走了多遠由字數算出，不另外存。不記你打的字、不記是在哪個 App 打的、不記每次打字的時間點。這份帳本不連網、不拿去分析；在設定裡清除貓咪紀錄時一併清空，旅程也回到起點。iOS 沒開「允許完整取用」時，鍵盤不會把這些交給 App。
- **成就（iOS、Android）**：只記數字：每種打法打了多少字、最近八天各打了多少、最快的紀錄、用過哪幾個顏文字，和某件事有沒有發生過，例如打出 GG。打的字只在記憶體裡看一眼，不存下來；密碼和電話欄位完全不算。App 另外記下拿到的成就和日期、穿過哪些皮膚、哪天打開過。都存在這台裝置上，不上傳。清除小貓紀錄時，計數一併清空，拿到的成就會留著。iOS 沒開「允許完整取用」時，鍵盤不會把計數交給 App。
- **鍵盤記錄（iOS）**：最近幾百次叫出鍵盤的時間、花了多久、剩下多少記憶體和穿的皮膚，用來查鍵盤為什麼沒出現。裡面沒有你打的字，也沒有你在哪個 App 打字。只有你自己在「設定」的「關於」按「分享」時，才會離開這台裝置。
- **打字紀錄（macOS、Windows）**：輸入法把送出的字數累加到同一種只增不減的帳本，存在這台電腦你自己的使用者資料夾（macOS 是 `~/Library/Application Support/Meowpuut/`，Windows 是 `%LOCALAPPDATA%\Meowpuut\`）：字數總計、有打字的日子（只記是哪一天，用本地的日序號）、當天字量的級距（五級）、一天裡的哪個時段，以及候選窗上有沒有貓。不記你打的字、不記是在哪個程式打的、不記每次打字的時間點；檔案分批寫入（大約每分鐘一次，以及切換輸入法或離開輸入欄位時），不會每按一鍵就寫。Windows 在商店 App（AppContainer）、安全桌面、密碼欄和唯讀欄位裡不記。這份帳本不連網、不拿去分析。macOS 在喵撲設定的「選詞記憶」頁、Windows 在工作列輸入指示的右鍵選單可以清除；Windows 移除喵撲時一併刪除。
- **設定**：外觀、輸入方式、繁體或簡體等你自己調過的選項。
- **桌面貓（macOS、Windows 的 Steam 版）**：輸入法每次按鍵後，只告訴同一台電腦上的桌面貓程序「喵撲貓窩」幾個累計數字（按了幾下、送出幾次、送出幾個字）、是否正在組字、組字起點的粗略位置（對齊 8 點的格子）、在哪個螢幕，以及候選窗是否展開、在上方還是下方。不含你打的字、不含按了哪個鍵、不含游標的確切位置或時間。這些只在這台電腦上的兩個喵撲程式之間傳遞（macOS 會檢查雙方的程式簽章），貓窩只在記憶體裡拿來讓貓陪你走，不寫檔、不上傳；貓窩回給輸入法的只有「哪幾隻貓在桌面上」。在密碼欄裡不傳。
- **時間花在哪裡（Steam 版，預設關閉）**：你打開後，喵撲貓窩在本機累計每天各類 App（寫作、程式、設計、瀏覽、通訊、影音、遊戲、學習、辦公、其他）用了幾分鐘，以及大約在一天的哪個時段。它只看前景是哪個 App、你多久沒動鍵盤或滑鼠；App 的識別碼只在記憶體裡拿來分類，查完就丟。不讀視窗標題、網址或文件內容，不需要螢幕錄製、輔助使用或輸入監控權限。檔案（macOS 是 `~/Library/Application Support/Meowpuut/Activity.bin`）只有類別、分鐘數和時段，不存 App 名稱、識別碼、標題、網址或時間點，不連網、不上傳。你可以讓個別 App 不被記錄、隨時暫停；關掉「記錄時間花在哪裡」就不再偵測也不再記錄；在喵撲貓窩的選單（選單列的貓，或在貓身上按右鍵）選「清除時間紀錄」可刪除全部天數。
- **Steam 成就與好友狀態（Steam 版）**：只有陪伴 App「喵撲」會連 Steam，輸入法和喵撲貓窩都不連。開啟 App 時，它照本機的打字紀錄算出新達成的成就，只告訴 Steam 是哪幾個成就，不送字數或其他數字；成就開關關掉時不送。「讓 Steam 好友看到我在做什麼」預設關閉，要先開「記錄時間花在哪裡」才能開。開啟後，喵撲會把一行狀態交給 Steam，顯示在你的 Steam 好友清單裡，例如「喵撲・在寫程式」。狀態只有目前的 App 類別；你另外打開「顯示 App 名稱」或「顯示正在聽的歌」時，才加上 App 的顯示名稱或歌名。全螢幕和玩遊戲時一律只顯示「專心中」。歌名在 macOS 只問「音樂」和 Spotify（第一次會由系統問你是否允許），在 Windows 讀系統的媒體控制；只即時送出，不寫檔。分享有時限（1 小時、今天、直到你關掉），時間到、關掉開關或結束 App 時，喵撲會清除這行狀態。交給 Steam 的內容依 Steam 自己的隱私政策處理；Steam 也會照常顯示你正在玩「喵撲」。
- **Steam 雲端（Steam 版，預設關閉）**：你在陪伴 App「喵撲」打開後，這台電腦的打字紀錄帳本（上面「打字紀錄」那一份：固定長度、只有數字）會以 `ledger-<隨機碼>.bin` 複製一份到你自己的 Steam 雲端。你在另一台電腦打開喵撲時，會把兩邊的數字合起來顯示。每台電腦只寫自己的那一份，不改別台的。選詞記憶、短語、你打的字、「時間花在哪裡」的紀錄、App 名稱和各項設定永遠不會上傳。隨機碼是第一次打開時隨機產生的，和你的電腦或帳號都對不上。關掉時，這台電腦的那一份會從雲端刪除。只有陪伴 App 會連 Steam。
- Apple 裝置上的本機檔案可能隨系統備份（例如 iCloud 備份），取決於你的裝置設定。Android 版的應用程式備份已停用。

## 照片

iOS 與 Android 的喵撲宿主 App，以及 macOS 與 Windows 的陪伴 App「喵撲」，會展示米米莫和莫莫的生活照。照片透過香港 Google Cloud Storage 的公開唯讀端點載入，快取在本機，每天換一個順序。請求只是對公開清單檔與圖片檔的一般 GET：不帶 cookie，不帶任何帳號、個人資料或裝置追蹤識別碼，User-Agent 是通用字串；和連上任何網站一樣，對方的伺服器看得到你的 IP 位址。陪伴 App 把清單與看過的照片存在自己資料夾的 `Photos/`（macOS 是 `~/Library/Application Support/Meowpuut/Photos/`，Windows 是 `%LOCALAPPDATA%\Meowpuut\Photos\`）；沒有網路時用存著的，清單更新時，清單上沒有的檔案會刪掉。鍵盤與輸入法本身不連網，唯一的例外是 iPhone 和 iPad 打開 iCloud 選詞同步時，鍵盤會連你自己的 iCloud。喵撲貓窩不連網。陪伴 App 連網只有照片、下面的「更新和下載」，以及上面寫的 Steam 成就、好友狀態與雲端。按「存到照片」（iOS）時，系統會問你是否允許把那張照片加進你的相簿；喵撲不讀取你相簿或電腦裡的任何照片。

## 喵撲 ID、公開的家、分享和檢舉（iOS、Android 的喵撲 App）

這些功能連到 `meowpuut.com`。鍵盤不會用到它們，不用也能打字。

- **喵撲 ID（選用）**：你綁定時，App 送出這台裝置產生的公鑰、裝置型號、App 版本，以及一份資格證明（iOS 是 App Store 的證明，Android 是啟用憑證）。證明只存摘要，不存原文。帳號在網站上註冊，網站另外存你的信箱和顯示名稱，見 <https://meowpuut.com/privacy>。綁定後，主機存裝置的公鑰、名稱、App 版本、建立時間和最後連線時間。
- **解除綁定**：主機會刪掉這台裝置的資料，只留公鑰的編號，以及留 90 天的安全記錄。解除綁定時，公開的家會一併收回。刪除帳號要在網站上做。
- **公開小貓的家（選用）**：你按下公開後，家裡的擺設等內容會做成一份快照存到主機，拿到代碼的人都能看。收回後，快照的內容會清空，代碼不能再用。去別人家時，App 送出你輸入的代碼。
- **分享碼**：打開 App 或匯入主題時，App 會取一份不適合分享的作品清單（最多每 6 小時一次），只送出清單的序號。匯入短分享碼時，會送出那組碼來取得主題。
- **檢舉**：你檢舉時，App 送出被檢舉的內容或代碼、你選的理由和你寫的備註。已綁定的裝置會附上裝置簽章，沒有綁定就不帶帳號。檢舉記錄留 90 天；被檢舉內容的副本在處理完之後再留 90 天。
- 目前的 App 不會上傳打字字數等統計。

## 啟用碼（Android）

你在 App 輸入啟用碼時，App 把啟用碼、由裝置算出的雜湊和 App 版本送到我們的啟用主機，用來確認這組碼可以用在哪幾台裝置。之後鍵盤只在本機驗證。

## 更新和下載

- 小貓家園的資料在你按下載之後，才從 `dl.meowpuut.com` 下載到這台裝置。
- 從 iPhone 2.0.0、Android 26A050、macOS 26A038 和 Windows 26A005 起，喵撲 App 會從同一台主機讀一份更新清單，看有沒有新版本、新皮膚，或需要先關掉的功能，並下載皮膚。要不要更新由 App 在你的裝置上比對。
- 這些請求不帶帳號、裝置識別碼、你裝了哪些皮膚或打字內容。主機看得到 IP 位址和一般的連線資訊，例如 App 名稱和版本。

macOS 與 Windows 的陪伴 App「喵撲」開著時，會向 `dl.meowpuut.com` 問有沒有新版本，最多一小時一次；「有新版本時提醒」和「皮膚自動更新」都關掉後，只有按「現在檢查」才會問。「皮膚自動更新」開著時，清單上有新的皮膚就從同一個網址下載，存在自己資料夾的 `Skins/`。清單也能暫時關掉出了問題的功能或皮膚，你的設定會留著。請求都是對公開檔案的一般 GET，不帶 cookie、帳號、裝置識別碼，也不說你裝的是哪一版。App 不會自己安裝新版本，只會打開官網的下載頁。輸入法本身不連網。

## 主機的連線記錄

- `meowpuut.com` 的存取記錄含 IP 位址、時間和連到的網址，最長留 90 天。
- 申請綁定時的 IP 隨配對請求保存，請求到期後約一小時刪除；綁定成功的安全記錄也含 IP，留 90 天。
- 照片的儲存桶沒有打開存取記錄，我們沒有保存看照片的人的 IP。Google 和 Cloudflare 是我們用的主機服務，會依自己的政策處理連線資訊。

我們用這些資料提供上面的功能、確認資格和處理檢舉，不賣給別人，也不拿來做廣告。

## 兒童

喵撲沒有專門給兒童的功能。不綁定喵撲 ID、不公開家、不檢舉，也可以打字。要刪除資料，可以在網站刪除帳號，或到下面的地方聯絡我們。

## 這份說明如果更改

會更新這一頁和上面的日期。

## 聯絡

有問題請到 <https://meowpuut.com/#/feedback>（或 <https://github.com/Krysta1ll/Meowpuut/issues>）留言；官方網站為 <https://meowpuut.com/#/meowpuut>，官網隱私說明見 <https://meowpuut.com/privacy>。

---

# Privacy Policy (English)

Last updated: 25 December 2026

Meowpuut (喵撲) is a keyboard. This policy covers Meowpuut on iOS, iPadOS, macOS, Android and Windows.

**In short:** Typing is processed on your device, and we never receive what you type. On iPhone and iPad, you can choose to sync Chinese word choices through your own iCloud account. Only when you bind a Meowpuut ID, publish your cats' home, report content or enter an activation code are the items listed below sent to our servers and stored.

**What the keyboard sees.** Key presses are used on the device to calculate candidates. When word-choice memory is enabled, the keyboard saves confirmed choices on the device. On iOS, "Allow Full Access" is optional and enables custom typing sounds, keyboard haptics and iCloud word-choice sync. Basic typing and local word-choice memory work offline. On iOS and Android, cat affinity and the journey statistics, and on macOS and Windows the typing records, use on-device counts of committed characters, days and pet interactions. You can type without an account; a Meowpuut ID is optional. There are no ads, analytics or trackers, and no third-party SDKs except Valve's Steamworks SDK in the Steam version, used only for achievements, friend status and the optional Steam Cloud (below).

**Chinese candidates (iOS, Android).** When you begin a new word, the keyboard reads the text before the cursor and gives it to the engine on your device, so that candidates fit what comes before. This happens only in memory; nothing is written to a file, logged or uploaded. For English candidates, digits, Chinese and earlier text are not used.

**What is stored on your device.** Depending on the platform, the keyboard may store confirmed word choices, their frequency, context and selected symbols to rank common candidates. You can turn memory off or clear it in settings. On Android, password fields and fields that disable personalized learning do not use or update memory. On Apple devices, local files may be included in system backups. Android app backup is disabled.

**Journey statistics on iOS and Android.** The statistics page of the Meowpuut app adds the cats' records up into a ledger that only grows and is stored on this device: the total number of characters typed, the days on which you typed (only which day, as a local day number), that day's amount in five steps, which cat was there, the part of the day, and the cats' interaction counts and familiarity. How far the journey has gone is worked out from the character count and is not stored separately. It does not record what you type, which app you typed in, or when each keystroke happened. The ledger is never sent anywhere or analysed, and clearing the cat records in settings clears it too and sends the journey back to the start. On iOS, without "Allow Full Access" the keyboard does not hand these records to the app.

**Achievements on iOS and Android.** Only numbers are kept: how many characters you typed with each input method, how many on each of the last eight days, your fastest records, which kaomoji you have used, and whether something has happened, such as typing GG. What you type is looked at in memory and not stored; password and phone fields are not counted at all. The app also keeps which achievements you earned and when, which skins you have worn and on which day it was last opened. All of it stays on this device. Clearing the cat records clears the counts; earned achievements stay. On iOS, without "Allow Full Access" the keyboard does not hand the counts to the app.

**Keyboard log on iOS.** When the keyboard was opened the last few hundred times, how long it took, how much memory was free and which skin was on, to find out why a keyboard did not come up. It holds nothing you typed and not which app you typed in. It leaves this device only when you tap Share under Settings > About.

**Typing records on macOS and Windows.** The input method adds the characters you commit to the same kind of ledger, kept in your own user folder on this computer (`~/Library/Application Support/Meowpuut/` on macOS, `%LOCALAPPDATA%\Meowpuut\` on Windows): the total number of characters, the days on which you typed (only which day, as a local day number), that day's amount in five steps, the part of the day, and whether the cats were on the candidate window. It does not record what you type, which program you typed in, or when each keystroke happened, and the file is written in batches (about once a minute, and when you switch input methods or leave a text field), never on every key. On Windows nothing is recorded in Store apps (AppContainer), on the secure desktop, or in password and read-only fields. The ledger is never sent anywhere or analysed. You can clear it on the "選詞記憶" page of Meowpuut's settings on macOS, and from the right-click menu of the input indicator on the taskbar on Windows; uninstalling Meowpuut on Windows deletes it.

**Desk cats on macOS and Windows (Steam version).** After each key, the input method tells the desk-cat program on the same computer, 喵撲貓窩 (Meowpuut Desk), only a few running counts (keys pressed, commits, characters committed), whether a word is being composed, a coarse position where the composition starts (on an 8-point grid), which screen, and whether the candidate window is expanded and above or below the line. It never includes what you type, which key you pressed, the exact caret position, or a time. This passes only between the two Meowpuut programs on this computer (on macOS each checks the other's code signature); Meowpuut Desk uses it in memory to let the cats walk with you, and neither writes it to a file nor sends it anywhere. All it tells the input method back is which cats are out on the desktop. Nothing is sent from password fields.

**Where your time goes (Steam version, off by default).** If you turn it on, Meowpuut Desk adds up, on this computer, how many minutes each day went to each kind of app (writing, coding, design, web, chat, media, games, learning, office, other) and roughly which part of the day. It only looks at which app is in front and how long since you last used the keyboard or mouse; an app's identifier is used in memory to find its category and then dropped. It never reads window titles, web addresses or documents, and needs no Screen Recording, Accessibility or Input Monitoring permission. The file (`~/Library/Application Support/Meowpuut/Activity.bin` on macOS) holds only categories, minutes and parts of the day: no app names, identifiers, titles, addresses or times, and it is never sent anywhere. You can exclude individual apps and pause at any time; turning "record where my time goes" off stops both the detection and the recording, and "清除時間紀錄" (Clear time records) in Meowpuut Desk's menu (the cat in the menu bar, or right-click a cat) deletes every day.

**Steam achievements and friend status (Steam version).** Only the companion app, Meowpuut, connects to Steam; the input method and Meowpuut Desk never do. When it opens, it works out from the typing records on this computer which achievements are newly reached and tells Steam only which achievements they are, never character counts or other numbers; nothing is sent while achievements are turned off. "Let Steam friends see what I'm doing" is off by default and needs "record where my time goes" turned on first. When it is on, Meowpuut hands Steam one line of status, shown in your Steam friends list, such as "Meowpuut · writing code". The line holds only the current kind of app; an app's display name or a song title is added only if you also turn on "show app name" or "show what I'm listening to". In full screen and in games it always says only "focused". On macOS song titles come only from Music and Spotify (the system asks you once whether to allow this); on Windows they come from the system's media controls. They are sent live and never written to a file. Sharing has a time limit (1 hour, today, or until you turn it off), and Meowpuut clears the line when time is up, when you turn sharing off, or when the app quits. What Steam receives is handled under Steam's own privacy policy, and Steam also shows, as usual, that you are playing Meowpuut.

**Steam Cloud (Steam version, off by default).** If you turn it on in the companion app, Meowpuut, a copy of this computer's typing-records ledger (the one described above: fixed-size, numbers only) is stored in your own Steam Cloud as `ledger-<random id>.bin`, and another computer of yours adds those numbers together with its own when Meowpuut opens there. Each computer writes only its own file and never changes another's. Word-choice memory, phrases, what you type, the "where your time goes" records, app names and settings are never uploaded. The random id is generated once, when you first turn it on, and cannot be traced to your computer or account. Turning it off deletes this computer's file from the cloud. Only the companion app connects to Steam.

**Custom dictionary on iOS and Android.** Manually added phrases and readings are saved in local settings and appear as candidates when the full reading matches. You can edit or delete individual entries. Clearing word-choice memory keeps the custom dictionary.

**Optional iCloud sync.** When enabled, Chinese word choices, their readings, selection counts and last-used times are encrypted and stored in the private CloudKit database of your Apple Account. The keyboard syncs them with your iCloud directly, and we cannot see them. This needs both "Allow Full Access" and word-choice memory to be on. Context history, emoji and kaomoji stay on the device. You can turn off sync or clear iCloud word-choice records in Meowpuut settings.

**Photos.** The iOS and Android host apps, and the companion app Meowpuut on macOS and Windows, show photos of the two cats. They are loaded from a public, read-only Hong Kong Google Cloud Storage bucket (`storage.googleapis.com`), cached on the device, and shown in an order that changes daily. Requests are plain GETs for the public list and image files: no cookies, no accounts, personal data or tracking identifiers, and a generic User-Agent; as with any website, the server can see your IP address. The companion app keeps the list and the photos it has shown in `Photos/` inside its own folder (`~/Library/Application Support/Meowpuut/Photos/` on macOS, `%LOCALAPPDATA%\Meowpuut\Photos\` on Windows); offline it uses what it has, and when the list changes, files no longer on it are deleted. The keyboards and input methods make no network connections, with one exception: on iPhone and iPad, the keyboard connects to your own iCloud when iCloud word-choice sync is on. Meowpuut Desk makes none. The companion app connects only for photos, for the updates and downloads described below, and for the Steam achievements, friend status and cloud described above. When you tap Save on iOS, the system asks whether the app may add that photo to your library. Meowpuut does not read the photos in your library or on your computer.

**Meowpuut ID, published homes, shares and reports (the Meowpuut app on iOS and Android).** These features connect to `meowpuut.com`. The keyboard does not use them, and you can type without them.

- *Meowpuut ID (optional).* When you bind one, the app sends a public key made on this device, the device model, the app version and a proof of eligibility (from the App Store on iOS, the activation receipt on Android). We store only a digest of the proof, not the proof itself. Accounts are registered on the website, which also stores your email address and display name; see <https://meowpuut.com/privacy>. Once bound, the server keeps the device's public key, name, app version, creation time and last connection time.
- *Unbinding.* The server deletes this device's data and keeps only the identifier of its public key and, for 90 days, the security record. Unbinding also takes down the home you published. Accounts are deleted on the website.
- *Publishing your cats' home (optional).* When you publish, a snapshot of the home, such as its furniture, is stored on the server, and anyone with the code can see it. When you withdraw it, the snapshot's contents are cleared and the code stops working. When you visit someone, the app sends the code you typed.
- *Share codes.* When you open the app or import a theme, the app fetches a list of works that are not suitable for sharing (at most once every 6 hours) and sends only the list's sequence number. Importing a short share code sends that code to get the theme.
- *Reports.* When you report something, the app sends the reported content or code, the reason you chose and any note you wrote. A bound device signs the report; otherwise it carries no account. Reports are kept for 90 days, and the copy of the reported content for 90 days after the case is closed.
- The current apps do not upload typing counts or other statistics.

**Activation codes (Android).** When you enter an activation code, the app sends the code, a hash computed from the device and the app version to our activation server, which checks which devices the code can be used on. After that, the keyboard verifies it on the device only.

**Updates and downloads.** The cats' home is downloaded from `dl.meowpuut.com` only after you tap download. From iPhone 2.0.0, Android 26A050, macOS 26A038 and Windows 26A005 on, the Meowpuut app also reads an update list from that server to see whether there is a new version, a new skin or a feature to switch off, and downloads skins. The app decides on your device whether to update. These requests carry no account, device identifier, list of your skins or anything you typed. The server can see your IP address and ordinary connection information, such as the app's name and version.

**Updates (macOS, Windows).** While its window is open, the companion app Meowpuut asks `dl.meowpuut.com` whether there is a newer version, at most once an hour; with both the reminder and automatic skin updates off it asks only when you press Check now. With automatic skin updates on, it downloads the new skins on that list from the same address into the `Skins/` folder of its own data. The list can also turn off a faulty feature or skin for a while; your settings are kept. The requests are plain GETs for public files, with no cookies, accounts or device identifiers, and they do not say which version you have. The app never installs a new version by itself; it opens the download page. The input method itself never goes online.

**Server records.** The access log of `meowpuut.com` holds IP addresses, times and the addresses requested, for up to 90 days. The IP address of a binding request is stored with the request and deleted about an hour after it expires; the security record of a completed binding also holds the IP address, for 90 days. Access logging is off for the photo bucket, so we keep no IP addresses of people viewing photos. Google and Cloudflare host these services and handle connection information under their own policies.

We use this data to provide the features above, check eligibility and handle reports. We do not sell it or use it for advertising.

**Children.** Meowpuut has no features aimed at children. You can type without binding a Meowpuut ID, publishing a home or reporting anything. To have data deleted, delete your account on the website or contact us below.

**Changes.** This page and its date will be updated.

**Contact.** <https://meowpuut.com/#/feedback> (or <https://github.com/Krysta1ll/Meowpuut/issues>). Official page: <https://meowpuut.com/#/meowpuut> · Website Privacy: <https://meowpuut.com/privacy>.
