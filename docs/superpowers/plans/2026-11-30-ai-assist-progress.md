# SDD ledger — plan: docs/superpowers/plans/2026-11-30-ai-assist.md

Implementation authorized by the user after design and test-plan review.

Ruling: Execute natively in the existing non-main codex/xlsone-international checkout, limiting edits to relevant C modules and feature documentation. Preserve the many unrelated dirty Swift/site files; no git metadata changes or external side effects are needed.

Pre-flight: task 1 publishes average/source metadata consumed by recipe/protocol and UI; tasks 2/3 publish canonical target IDs and operations consumed by HTTP and UI. The HTTP adapter never owns approval, and the UI commits only a revision-matched displayed candidate.

Baseline: previous core-only configuration has 5 passing CTest targets. No implementation changes yet.

2026-11-30: Tasks 1–3 core interfaces implemented and table-driven contracts passing (8 CTest targets). Added arithmetic average with finite-source counts, formula/error flags, pending export block, numeric average output, canonical template descriptors, strict protocol validation, scoped consent and secret-free settings. TDD caught and corrected a fixture mistakenly marking nonnumeric text as a numeric cached value.

Task 4: Direct in-process libcurl transport implemented (no command-line credentials), TLS verification, no redirects, bounded responses, cancellation/timeout handling and native macOS/Windows credential stores; Linux intentionally falls back to session memory. Starting desktop integration; transport loopback and full UI verification remain.


Completion: Tasks 1–6 implemented in this checkout; final focused review reports no remaining P1/P2 issues in its reproductions. Desktop settings/consent/test connection, asynchronous candidate preview, confirm-and-export, pending groups, whole-file exclusion/undo, manual precedence, historical recovery and strict local reuse are integrated. Added dependency/license/packaging configuration and c/README.md usage/data-boundary notes. Preserved all unrelated preexisting edits.

Final verification: /tmp/xlsone-ai-desktop builds with warnings as errors; /tmp/xlsone-ai-final-tests.log records 11 passing CTest groups and 1 socket test skipped by host restrictions. In-memory full-flow mock verifies 100×10 →10 requests and replay→0; actual XLSX roundtrip and sparse >4MiB recipe regressions pass. verify_no_qt.sh and git diff --check pass. SDL dummy UI screenshots inspected in scratch. Sanitizer executable startup stalled under the managed host, timed out and was stopped; no sanitizer result or real model result claimed. Windows/Linux builds/native key-store dialogs need release-machine verification. No Git metadata writes or publication.

Concurrent user steering: the case study innovation section was rewritten for leadership using the supplied business-focused example. Original Library identity libfile_07b6b216938c8191bbeea6f3a3bbdf92 retained, replaced version3→4; local PDF /tmp/xlsone-case-20261130/人工智能辅助政务报表逐级汇总_典型案例.pdf, four pages, body/title total1673 non-whitespace characters. New categories: business, mechanism, model, path; emphasizes workload, human review, repeatable business methods, local safety and provincial pilot promotion. User-facing final should prioritize this revised text/PDF.


Continuation build: added in-memory HTTP adapter regressions for 301/302/307/308, 401/403/429/500/503, timeout/cancel, 4MiB overflow and local no-auth headers. Found an installed-only startup crash: Homebrew sdl2-compat dlopens SDL3, absent from BundleUtilities dependency scanning. Added conditional SDL3/license bundling and explicit relocation. Added installed-bundle test that reproduces the crash before the fix, then checks signature, runtime minimum and actual AI-settings rendering. Also reproduced bundle plist claiming macOS12 while binaries require26; install-time metadata now reflects the actual maximum minimum from bundled Mach-O files before signing. Current Mac preview is arm64/macOS26, no release license public key or Apple notarization. Full suite 12 pass/1 socket skip; real model calls remain zero. Deliverable will be a private preview ZIP with usage notes and demo workbooks. No push/deployment.


2026-12-01 UI refinement: removed the fixed-position AI toolbar button after the user reported overlapping file actions. Added an always-available rules-menu settings entry and an 88px fixed inspector plan section with state-dependent preview/review links; actual enable switch stays in settings. Batch header now summarizes input counts and result stage. Updated source-scroll screenshot coordinates. Verified real rendered imported/selected-cell states with isolated test profile and injected model transport; source value copy succeeds. Removed hover-revealed exclusion from source rows because it displaced the copy target; file manager remains the explicit exclusion path. Existing workspace test now verifies settings access without input files. Package/readme are being refreshed without any real model call.


2026-12-01 key editor fix: replaced unsupported fixed bullet mask with per-character ASCII stars, reveal/hide, explicit paste and character count. Clicking a field reactivates SDL text input; show button also focuses the key field. Added manual typing/backspace/reopen-mask and real SDL dummy clipboard/replace/reveal checks. Live temporary credential was consumed only from non-echo stdin/memory, not saved to source/config/logs. GET models authenticated (200); initial connection test returned only reasoning with finish=length under max_tokens8. Added official-endpoint-only non-thinking options consistently to connection, classification and outbound preview; local compatible endpoints unchanged. Preserved arithmetic/weighted-average qualifiers in keyword summaries. Actual final integration passed: connection test; income=sum30; arithmetic-rate=average0.85; pending0; explicit preview/confirmation/export gate passed. No raw business workbooks transmitted. Fixed dormant loopback script to select expected-failure CLI mode; loopback test now runs in the restored environment.

2026-12-02 revision: separated service configuration from current-sheet scheme UI. Removed automatic model calls from import/refresh/settings saves, made AI opt-in on the selected sheet, isolated candidate contexts, preserved other sheets’ existing operations, and allowed unchanged local export while an optional suggestion is unadopted. Added selectable provider presets (Chat Completions compatible; editable model/address, no multiple-account management). Service selection clears draft credentials/consent without changing saved scheme.

Partial results: removed global AI/export block for skipped sheets. Display counts and paginated per-file/per-sheet reasons; XLSX replaces skipped template sheets with unmerged notices (no raw-unit figures) and appends unique exception report, including sheets missing from the template. Fixed ambiguous “majority” wording for tied dimensions to “reference size.” Regression tests reproduce insertion/missing-sheet failures before fix. Startup smoke exposed a native credential query waiting in managed macOS; defer model key reads to explicit AI actions and suppress authentication UI in C credential retrieval. Pending credentials are not deleted by unrelated config saves. Full verification/repackaging recorded after final run below.

Final 2026-12-02 verification: warnings-as-errors build succeeded; all 16 CTest groups passed (14.31 s), including actual installed bundle startup. verify_no_qt.sh and git diff --check passed. Configuration/provider chooser, scheme, exception details and normal workspace screenshots rendered and inspected. Rebuilt arm64 macOS26+ preview with updated instructions; release license/public notarization limitations retained. No credentials bundled or new real-model calls in this revision.

2026-12-02 UX/participation upgrade: validator groups dimensions plus header positions/content, accepts per-sheet strict majority and excludes only differing source sheets. Ties retain blocked zero-row navigation entries with explicit per-file dimensions. All desktop merge/preview/history reconstruction paths use validated source selection. Each result keeps a valid per-sheet template path for export, preventing an outlier workbook layout from becoming an export template. Service settings advanced controls collapsed, explicit progress/disabled test button, stale connection feedback cleared on edits. Current-sheet suggestions list actionable changes only; zero changes reports keeping existing operation. Added real 01/02/03/04 example regression (insert C column in 04): 03 participates, 04 excluded only from operations sheet, other sheet retains four sources, exported C6 checked independently. UI screenshots inspected for partial and blocked tabs plus settings.

2026-12-02 manual-review fix after reconnect: reproduced regression where a manual label hid a sum suggestion. New regression failed before change and passes through actual worker snapshots, unchanged displayed manual operation, preview, cancellation restoring manual operation, explicit adoption, recipe reuse, and pending-review rollback. Start rebuilds current context; request omits baseline operation; candidate count/display include manual items; explicit preview copies targets and releases manual protection only in the preview, preserving generic recipe/manual-priority APIs and late-result version checks. Percentage operations without explicit mean semantics and weighted arithmetic are converted to needs_review; added response-boundary regression (failed before guard). Replaced full-width action pills with compact settings form, dropdown, checkboxes, 40px primary actions and text utilities. Native settings screenshot inspected. 18 CTest groups passed in 13.63s; Qt check and diff whitespace check passed. This revision uses deterministic mock transports, no new real-key/model evaluation.

2026-12-02 direct-sheet UX: current-page AI entry now applies revision-matched results atomically in the grid without candidate/preview/accept dialogs. Worker snapshot marks direct-result mode, preserving legacy helper/test behavior for old saved candidates. The UI shows blue sum, purple average, gray labels and amber pending cells plus a legend; current-sheet panel handles progress, cancel, settings, manual-review navigation and explicit optional recipe saving. Results preserve other sheet operations and retain selected page/dialog if users navigate while work runs. Replaced main scheme-menu entry with save-current action. Added normal-entry regression that first failed against the old candidate workflow, then passed for direct sum, manual adjustment, save/reuse, pending field/manual resolution, transport failure, cancellation and switching pages while retaining unaffected sheet totals. Native workspace screenshot inspected. Final strict build and all 19 CTest groups passed in 12.77s, Qt and diff checks passed. No new live model calls.

## 2026-12-03 多表判断与界面清理

本轮优先解决判断口径，其次解决宽表定位，最后统一视觉层级。最容易出错的是把字段词义与运算范围混为一谈，因此模型使用同位置来源统计和多张表的有限关键词摘要，计算仍按同名表对应位置。本文列出本轮由 Codex 执行的验收顺序。

1. 用三份运营示例核对「累计完成」的匹配位置、单位一致性和求和值 2,480,000。有效的累计量可在本地确定，百分比、错误值和口径冲突继续人工判断。模型请求应同时包含表 1 和表 2 的结构线索，同时只返回本页处理方式。
2. 用宽表检查横向拖动、临界位置和已可见字段的定位，前两列固定，目标字段进入视口。
3. 验证主按钮、工作表标签和单元格状态的视觉区别。模型服务通过修正规则菜单设置。仅以颜色标示待人工判断的格子，右侧提供原因与定位。最后运行完整构建、回归和 macOS 安装包验证。

## 2026-12-04 本地规则与 AI 协同审查

目标是同一模板在不同来源数量下得到相同的模型请求，同时由本地规则核对本批的每份来源。本轮先以测试复现百分比误加总，再修正共用计算入口和字段上下文，最后验证保存方案与大批来源。

| 审查范围 | 发现和修改 |
| --- | --- |
| 字段识别 | 左邻格及同列数值倾向容易遗漏业务含义。提取同行指标、左侧分组、列标题、上层合并表头和计量单位。XLSX、BIFF8 保留合并范围，结构校验比较范围位置。 |
| 求和与平均 | 数值类型曾被用来直接推断可加性，弱词含「率」，金额词含「单价」。清理这些词，增加比例、单价、均值、加权和标识的业务约束。明确算术平均按有效数量计算。 |
| 数值证据 | 实际百分比样式、明确带百分号的文本、日期、错误值和无缓存结果的公式分别检查。本地计算统一核对单位与格式。对于无百分比格式的导出模板，出现百分比来源先核对模板。 |
| 标签与历史方案 | English 关键词使用词边界，避免 Paid 中的 id 误命中。保留标签共同前缀行为。方案按稳定结构保存，并兼容可匹配的旧方案。应用旧方案、刷新、恢复自动判断和手动操作都保留本地校验。 |
| 请求范围 | 固定模板字段作为判断项。来源数量、原值、有效值、空白和异常统计仅在本地使用。发送预览与实际请求共用筛选路径。识别时直接读取已有模板上下文，并记录当前页操作状态。 |
| 性能 | 常规判断只比较来源值是否相同，避免逐对比较全部取值。方案校验顺序遍历 JSON 条目，避免反复按索引查找。保留较早的普通数值和标签启发式，用于口径未声明的旧报表。 |
| 适用边界 | 识别基于同名同位置、有可识别行列结构的工作表。跨单元格运算、加权平均、异构模板自动映射、批次内业务重复申报及复杂多区域布局仍需专门处理。 |

回归覆盖合并表头、同行右侧单位、累计金额、普通完成率、明确算术平均、单价、混合格式、旧方案继续校验、空白字段的模板复用，以及英文 Paid amount。10、100、100,000 个合成来源的模型请求逐字节一致。10 万来源场景混入 1 条百分比，模型建议和旧方案均无法产生求和值。测试使用内存合成来源和模拟模型，真实十万张 XLSX 的文件扫描、耗时和内存仍待专项压测。20 组 CTest、纯 C 依赖检查与差异空白检查通过。


## 2026-12-07 1.2.0 发布

按用户已审定方案将右栏命名为「本表汇总规则」，主操作「用 AI 调整规则」，次操作「撤销 AI 修改」。四语按钮纵向排列以适配窄栏；初次进入设置，判断中可取消，完成显示当前表修改及待确认数量。待确认定位限定本表并循环。无变化的重复判断保留上一条撤销，后续人工修改仍优先。

严格构建及全部 22 组 CTest 通过（/tmp/xlsone-card-final-ctest.log，8.37 秒），四语实际工作区截图位于 /tmp/xlsone-card-review/；11 组发布工具测试、15 组英文站测试、纯 C 依赖检查通过。测试隔离原生另存对话框，未使用真实模型。用户已授权提交 GitHub、构建及中英文网站发布，发布进展以本次后续记录为准。

用户后续审阅要求两个按钮并排，允许缩短文案。最终采用「AI 调整规则 / 撤销 AI 修改」、繁体「AI 調整規則 / 復原 AI 變更」、英文「Adjust with AI / Undo AI changes」、日文「AIで調整 / AI変更を取り消す」。两按钮等高，右栏按当前字体的实际文字宽度预留空间；绘制、滚轮命中及来源点击验证共用宽度。全部 22 组测试再次通过（9.50 秒）。CI 同时修正 vcpkg curl 使用 ssl 特性、POSIX 宏在头文件前声明及 GCC 局部变量命名。

最终用户修订：按钮内不显示 AI，统一为「调整规则 / 撤销修改」，卡片标题旁独立 AI 标记。繁体「調整規則 / 復原變更」，英文「Adjust rules / Undo changes」，日文「ルールを調整 / 変更を取り消す」。并排等高，按字体测量按钮及标题空间。22 组 CTest 再次全通过（9.21 秒），最终四语截图 /tmp/xlsone-card-final-ui/。

最终说明按用户要求改为「由大语言模型决定各单元格是求和、取平均，还是按标签处理。」，三种译文同步。补齐 Windows SDL 入口宏隔离及 Debian 10 / Python 3.7 XML 命名空间兼容。

英文截图审阅补充：补齐 Average、Needs review、平均分母说明和批次数量的翻译，现有自动判断原因改为先查翻译目录。新增英文 Average 断言。Windows 测试入口使用宽字符参数转 UTF-8，保留中文路径回归。22 组本机测试全通过（9.93 秒）；四语截图 /tmp/xlsone-card-average-fixed/。
