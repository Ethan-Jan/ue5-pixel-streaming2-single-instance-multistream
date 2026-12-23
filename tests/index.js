// Node 26 以本 index.js 作为 `tests/` 目录入口，依次加载以下测试文件。
import './app.test.mjs';
import './admin-config.test.mjs';
import './admin-api.test.mjs';
import './admin-job.test.mjs';
import './admin-ini.test.mjs';
import './admin-command.test.mjs';
import './admin-ui.test.mjs';
import './cpp-contract.test.mjs'; // UE C++ 静态契约（macOS 侧无编译器）
import './protocol.test.mjs';
import './startup-args.test.mjs';
import './ue-root.test.mjs';
