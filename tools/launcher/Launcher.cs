// HokutoLauncher.cs - distribution package launcher (user decision 2026-12-16:
// include a launcher in the release package; online selectable from it).
// Built by tools/launcher/build_launcher.ps1 with the .NET Framework csc
// (C# 5 syntax only; runs on the Windows built-in .NET Framework 4.x - no
// extra runtime on the target machine). Source strings/comments are English
// by repo rule (no Japanese in sources).
//
// GUI: offline / online (Host = seat 1, Join = seat 2) launch of
// ps2EntryRunner.exe with the documented env surface; user-facing settings
// persist to runner_config\settings.ini (BOM-less; [data] and unknown keys
// preserved; managed keys written empty to neutralize stale values - the
// runner skips empty file values, ps2_settings.cpp LoadSettings).
// CLI mode (scripted verification; mirrors tools/run/online_seat_launch.ps1):
//   HokutoLauncher.exe --mode online --seat 1 --peer 127.0.0.1:25501
//     [--port N] [--nat auto --nat-server IP:PORT --room ID] [--frame-delay N]
//     [--charselect-sync 0|1] [--local-input script|hid] [--pad-vid-pid V:P]
//     [--input-script FILE] [--nav SPEC] [--state-load-at N] [--state-load-path P]
//     [--online-target-frames N] [--connect-timeout-ms N] [--print-env]
//     [--launch [--no-wait]] [--no-save] [--log-prefix PREFIX]
// Harness-only extras (input script / nav / state load) are CLI-only; the GUI
// never injects them (human play navigates with keyboard/controller).
// CLI --launch redirects runner stdout/stderr to files (default
// <dir>\logs\runner_{out,err}.log; --log-prefix renames) and waits for exit
// by default so scripts can check logs and the exit code.
// NOTE: the exe is a GUI-subsystem binary (no console window on double-click),
// so shell callers must use Start-Process -Wait -PassThru to wait for it and
// read its exit code - a bare '& exe' call returns immediately for GUI
// subsystem processes and leaves $LASTEXITCODE unset.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Windows.Forms;
// Aliases: inside Form subclasses the simple name Size binds to the inherited
// Form.Size property (CS0118) and Point is not re-exported by WinForms, so
// the Drawing types are referenced through unambiguous aliases.
using DPoint = System.Drawing.Point;
using DSize = System.Drawing.Size;

namespace HokutoLauncher
{
    internal sealed class LaunchConfig
    {
        public bool Online;
        public int Seat = 1;            // 1 = host, 2 = join
        public int Port = 25500;        // own bind port
        public string PeerIp = "127.0.0.1";
        public bool NatAuto;            // false = direct peer exchange
        public string NatServer = "";   // rendezvous/relay mediator IP:PORT
        public string Room = "";
        public int FrameDelay = 2;      // design 12.4 default
        public bool CharSelectSync = true;
        public string LocalInput = "";  // "" = runner default; script/hid
        public string PadVidPid = "";
        public int ConnectTimeoutMs = 0;   // 0 = runner default (30000)
        public int OnlineTargetFrames = 0; // 0 = runner default (20000)
        public string InputScriptFile = ""; // CLI-only (harness)
        public string Nav = "";             // CLI-only (harness)
        public int StateLoadAt = 0;         // CLI-only (harness)
        public string StateLoadPath = "";   // CLI-only (harness)
        public string LogPrefix = "";       // CLI-only; empty = logs\runner_*
        public bool NoSave;                 // CLI: skip settings.ini write
        public bool NoWait;                 // CLI: do not wait for the runner
    }

    internal static class Ini
    {
        // Managed (section, key) -> env name. The launcher owns these keys in
        // settings.ini; every other key (e.g. [data] hk_b/require_hk_b) is
        // preserved verbatim.
        public static readonly string[,] Managed = new string[,] {
            { "session", "mode", "PS2X_GGPO_MODE" },
            { "session", "seat", "PS2X_GGPO_SEAT" },
            { "session", "port", "PS2X_GGPO_PORT" },
            { "session", "peer", "PS2X_GGPO_PEER" },
            { "session", "frame_delay", "PS2X_GGPO_FRAME_DELAY" },
            { "nat", "mode", "PS2X_GGPO_NAT" },
            { "nat", "server", "PS2X_GGPO_NAT_SERVER" },
            { "nat", "room", "PS2X_GGPO_ROOM" },
            { "charselect", "sync", "PS2X_ONLINE_CHARSELECT_SYNC" },
            { "input", "local_input", "PS2X_ONLINE_LOCAL_INPUT" },
            { "input", "pad_vid_pid", "PS2X_PAD_CONTROLLER_VID_PID" },
        };

        public static string StripComment(string line)
        {
            int cut = -1;
            int hash = line.IndexOf('#');
            int semi = line.IndexOf(';');
            if (hash >= 0) cut = hash;
            if (semi >= 0 && (cut < 0 || semi < cut)) cut = semi;
            return cut < 0 ? line : line.Substring(0, cut);
        }

        // Reads the ini into "section.key" -> value (lower-cased, like the
        // runner parser). Comments stripped; unknown sections/keys kept.
        public static Dictionary<string, string> Read(string path)
        {
            var result = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            if (!File.Exists(path)) return result;
            string section = "";
            foreach (string raw in File.ReadAllLines(path))
            {
                string line = StripComment(raw).Trim();
                if (line.Length == 0) continue;
                if (line[0] == '[' && line[line.Length - 1] == ']')
                {
                    section = line.Substring(1, line.Length - 2).Trim();
                    continue;
                }
                int eq = line.IndexOf('=');
                if (eq < 0) continue;
                string key = line.Substring(0, eq).Trim();
                string value = line.Substring(eq + 1).Trim();
                if (section.Length > 0 && key.Length > 0)
                    result[section.ToLowerInvariant() + "." + key.ToLowerInvariant()] = value;
            }
            return result;
        }

        // Writes desired values for the managed keys. Existing lines are
        // replaced in place; missing keys are appended in a fresh section block
        // at the end (the runner parser merges repeated section headers). An
        // empty desired value neutralizes the key (runner keeps its default).
        // Written BOM-less: a BOM would blind ParseIniFile to the first header.
        public static void Write(string path, Dictionary<string, string> desired)
        {
            var written = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            var output = new List<string>();
            string section = "";
            if (File.Exists(path))
            {
                foreach (string raw in File.ReadAllLines(path))
                {
                    string trimmed = StripComment(raw).Trim();
                    bool replaced = false;
                    if (trimmed.Length > 0 && trimmed[0] == '[' && trimmed[trimmed.Length - 1] == ']')
                    {
                        section = trimmed.Substring(1, trimmed.Length - 2).Trim();
                    }
                    else if (section.Length > 0)
                    {
                        int eq = trimmed.IndexOf('=');
                        if (eq >= 0)
                        {
                            string key = trimmed.Substring(0, eq).Trim().ToLowerInvariant();
                            string id = section.ToLowerInvariant() + "." + key;
                            string value;
                            if (desired.TryGetValue(id, out value))
                            {
                                output.Add(key + " = " + value);
                                written.Add(id);
                                replaced = true;
                            }
                        }
                    }
                    if (!replaced) output.Add(raw);
                }
            }
            var pending = new List<string>();
            string lastSection = "";
            for (int i = 0; i < Managed.GetLength(0); i++)
            {
                string sec = Managed[i, 0];
                string key = Managed[i, 1];
                string id = sec.ToLowerInvariant() + "." + key.ToLowerInvariant();
                if (written.Contains(id)) continue;
                string value;
                if (!desired.TryGetValue(id, out value)) continue;
                if (sec != lastSection)
                {
                    pending.Add("[" + sec + "]");
                    lastSection = sec;
                }
                pending.Add(key + " = " + value);
            }
            output.AddRange(pending);
            string dir = Path.GetDirectoryName(Path.GetFullPath(path));
            if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
            File.WriteAllText(path, string.Join("\r\n", output.ToArray()) + "\r\n",
                               new UTF8Encoding(false));
        }
    }

    internal static class LauncherCore
    {
        // Seat port pairing (online_seat_launch.ps1): seat1 = (25500, 25501),
        // seat2 = reverse. Custom ports fall back to own+1.
        public static int PeerPortFor(int ownPort)
        {
            if (ownPort == 25500) return 25501;
            if (ownPort == 25501) return 25500;
            return ownPort + 1;
        }

        public static Dictionary<string, string> BuildEnv(LaunchConfig cfg, string dir)
        {
            var env = new Dictionary<string, string>();
            // GPU GS only (user decision 2026-12-11: CPU GS forbidden; GPU init
            // failure aborts - no silent CPU fallback).
            env["PS2X_GS_BACKEND"] = "pcsx2";
            env["PS2X_GS_AUTHORITATIVE"] = "1";
            env["PS2X_PCSX2GS_DLL"] = Path.Combine(dir, "pcsx2gs.dll");
            env["PS2X_PCSX2GS_RESOURCES"] = Path.Combine(dir, "resources");
            env["PS2X_PCSX2GS_CACHE"] = "gs_cache";
            env["PS2X_PCSX2GS_VSYNC"] = "0";
            if (!cfg.Online) return env;
            env["PS2X_GGPO_MODE"] = "online";
            env["PS2X_SCHED_DETERMINISTIC"] = "1";
            env["PS2X_GGPO_SEAT"] = cfg.Seat.ToString();
            env["PS2X_GGPO_PORT"] = cfg.Port.ToString();
            env["PS2X_GGPO_FRAME_DELAY"] = cfg.FrameDelay.ToString();
            env["PS2X_ONLINE_CHARSELECT_SYNC"] = cfg.CharSelectSync ? "1" : "0";
            if (cfg.NatAuto)
            {
                env["PS2X_GGPO_NAT"] = "auto";
                if (cfg.NatServer.Length > 0) env["PS2X_GGPO_NAT_SERVER"] = cfg.NatServer;
                if (cfg.Room.Length > 0) env["PS2X_GGPO_ROOM"] = cfg.Room;
            }
            else
            {
                env["PS2X_GGPO_PEER"] = cfg.PeerIp + ":" + PeerPortFor(cfg.Port).ToString();
            }
            if (cfg.ConnectTimeoutMs > 0)
                env["PS2X_GGPO_CONNECT_TIMEOUT_MS"] = cfg.ConnectTimeoutMs.ToString();
            if (cfg.OnlineTargetFrames > 0)
                env["PS2X_GGPO_ONLINE_TARGET_FRAMES"] = cfg.OnlineTargetFrames.ToString();
            if (cfg.LocalInput.Length > 0) env["PS2X_ONLINE_LOCAL_INPUT"] = cfg.LocalInput;
            if (cfg.PadVidPid.Length > 0) env["PS2X_PAD_CONTROLLER_VID_PID"] = cfg.PadVidPid;
            // Harness-only extras (CLI verification path; the GUI never sets).
            if (cfg.InputScriptFile.Length > 0) env["PS2X_ONLINE_INPUT_FILE"] = cfg.InputScriptFile;
            if (cfg.Nav.Length > 0) env["PS2X_ONLINE_NAV"] = cfg.Nav;
            if (cfg.StateLoadAt > 0) env["PS2X_STATE_LOAD_AT"] = cfg.StateLoadAt.ToString();
            if (cfg.StateLoadPath.Length > 0) env["PS2X_STATE_LOAD_PATH"] = cfg.StateLoadPath;
            return env;
        }

        // settings.ini desired values for the current config. Offline only
        // neutralizes the stale session mode (the NAT/charselect/input hooks
        // are online-gated in the runner, so their keys are inert offline);
        // direct mode writes nat.mode=off and neutralizes stale server/room;
        // NAT-auto writes server/room and neutralizes the stale peer key.
        public static Dictionary<string, string> DesiredIni(LaunchConfig cfg)
        {
            var d = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            if (!cfg.Online)
            {
                d["session.mode"] = "";
                return d;
            }
            d["session.mode"] = "online";
            d["session.seat"] = cfg.Seat.ToString();
            d["session.port"] = cfg.Port.ToString();
            d["session.peer"] = cfg.NatAuto ? "" : (cfg.PeerIp + ":" + PeerPortFor(cfg.Port));
            d["session.frame_delay"] = cfg.FrameDelay.ToString();
            d["nat.mode"] = cfg.NatAuto ? "auto" : "off";
            d["nat.server"] = cfg.NatAuto ? cfg.NatServer : "";
            d["nat.room"] = cfg.NatAuto ? cfg.Room : "";
            d["charselect.sync"] = cfg.CharSelectSync ? "1" : "0";
            d["input.local_input"] = cfg.LocalInput;
            d["input.pad_vid_pid"] = cfg.PadVidPid;
            return d;
        }

        public static void Prefill(LaunchConfig cfg, string dir)
        {
            Dictionary<string, string> ini = Ini.Read(Path.Combine(dir, "runner_config", "settings.ini"));
            string v;
            if (ini.TryGetValue("session.mode", out v) && v == "online") cfg.Online = true;
            if (ini.TryGetValue("session.seat", out v)) { int n; if (int.TryParse(v, out n) && n == 2) cfg.Seat = 2; }
            if (ini.TryGetValue("session.port", out v)) { int n; if (int.TryParse(v, out n) && n > 0) cfg.Port = n; }
            if (ini.TryGetValue("session.peer", out v) && v.Length > 0)
            {
                int colon = v.LastIndexOf(':');
                if (colon > 0) cfg.PeerIp = v.Substring(0, colon);
                else cfg.PeerIp = v;
            }
            if (ini.TryGetValue("nat.mode", out v) && v == "auto") cfg.NatAuto = true;
            if (ini.TryGetValue("nat.server", out v)) cfg.NatServer = v;
            if (ini.TryGetValue("nat.room", out v)) cfg.Room = v;
            if (ini.TryGetValue("session.frame_delay", out v)) { int n; if (int.TryParse(v, out n) && n >= 0 && n <= 10) cfg.FrameDelay = n; }
            if (ini.TryGetValue("charselect.sync", out v) && (v == "0" || v == "false" || v == "off")) cfg.CharSelectSync = false;
            if (ini.TryGetValue("input.local_input", out v)) cfg.LocalInput = v;
            if (ini.TryGetValue("input.pad_vid_pid", out v)) cfg.PadVidPid = v;
        }

        public static string CheckFiles(string dir, out string error)
        {
            error = "";
            string exe = Path.Combine(dir, "ps2EntryRunner.exe");
            string[] files = { exe, Path.Combine(dir, "SLPM_666.60"), Path.Combine(dir, "pcsx2gs.dll") };
            foreach (string f in files)
                if (!File.Exists(f)) { error = "missing required file: " + f; return ""; }
            if (!Directory.Exists(Path.Combine(dir, "resources")))
            { error = "missing required directory: resources"; return ""; }
            return exe;
        }

        public static Process StartRunner(LaunchConfig cfg, string dir, bool redirect)
        {
            string error;
            string exe = CheckFiles(dir, out error);
            if (error.Length > 0) throw new IOException(error);
            var psi = new ProcessStartInfo();
            psi.FileName = exe;
            psi.Arguments = "SLPM_666.60";
            psi.WorkingDirectory = dir;
            psi.UseShellExecute = false;
            foreach (KeyValuePair<string, string> kv in BuildEnv(cfg, dir))
                psi.EnvironmentVariables[kv.Key] = kv.Value;
            if (redirect)
            {
                string logsDir = Path.Combine(dir, "logs");
                Directory.CreateDirectory(logsDir);
                string outLog = Path.Combine(logsDir, "runner_out.log");
                string errLog = Path.Combine(logsDir, "runner_err.log");
                if (cfg.LogPrefix.Length > 0)
                {
                    outLog = Path.Combine(dir, cfg.LogPrefix + "_out.log");
                    errLog = Path.Combine(dir, cfg.LogPrefix + "_err.log");
                }
            psi.RedirectStandardOutput = true;
            psi.RedirectStandardError = true;
            // AutoFlush per line: the default buffered StreamWriter loses the
            // trailing partial buffer when the launcher exits (observed
            // 2026-12-16: seat err/out logs truncated at 1024-byte multiples,
            // loop-end/battle-entry lines lost). Log capture is not perf
            // critical, so flush every line.
            StreamWriter outW = new StreamWriter(outLog, false);
            StreamWriter errW = new StreamWriter(errLog, false);
            outW.AutoFlush = true;
            errW.AutoFlush = true;
                Process p = Process.Start(psi);
                p.OutputDataReceived += delegate(object s, DataReceivedEventArgs e) { if (e.Data != null) outW.WriteLine(e.Data); };
                p.ErrorDataReceived += delegate(object s, DataReceivedEventArgs e) { if (e.Data != null) errW.WriteLine(e.Data); };
                p.BeginOutputReadLine();
                p.BeginErrorReadLine();
                return p;
            }
            return Process.Start(psi);
        }
    }

    internal static class Program
    {
        [STAThread]
        private static int Main(string[] args)
        {
            string dir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\', '/');
            try
            {
                if (args.Length > 0 && args[0].Length > 1 && args[0][0] == '-' && args[0][1] == '-')
                    return RunCli(args, dir);
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine("launcher error: " + ex.Message);
                return 2;
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm(dir));
            return 0;
        }

        private static bool GetVal(string[] args, string name, out string value)
        {
            value = "";
            for (int i = 0; i < args.Length; i++)
            {
                if (args[i] == name && i + 1 < args.Length) { value = args[i + 1]; return true; }
            }
            return false;
        }

        private static bool HasFlag(string[] args, string name)
        {
            foreach (string a in args) if (a == name) return true;
            return false;
        }

        private static int RunCli(string[] args, string dir)
        {
            var cfg = new LaunchConfig();
            LauncherCore.Prefill(cfg, dir);
            string v;
            if (GetVal(args, "--mode", out v)) cfg.Online = (v == "online");
            if (GetVal(args, "--seat", out v)) { int n; if (int.TryParse(v, out n)) cfg.Seat = n; }
            if (GetVal(args, "--port", out v)) { int n; if (int.TryParse(v, out n) && n > 0) cfg.Port = n; }
            if (GetVal(args, "--peer", out v) && v.Length > 0)
            {
                int colon = v.LastIndexOf(':');
                if (colon > 0) { cfg.PeerIp = v.Substring(0, colon); cfg.NatAuto = false; }
                else { cfg.PeerIp = v; cfg.NatAuto = false; }
            }
            if (GetVal(args, "--nat", out v)) cfg.NatAuto = (v == "auto");
            if (GetVal(args, "--nat-server", out v)) cfg.NatServer = v;
            if (GetVal(args, "--room", out v)) cfg.Room = v;
            if (GetVal(args, "--frame-delay", out v)) { int n; if (int.TryParse(v, out n) && n >= 0 && n <= 10) cfg.FrameDelay = n; }
            if (GetVal(args, "--charselect-sync", out v)) cfg.CharSelectSync = !(v == "0" || v == "false" || v == "off");
            if (GetVal(args, "--local-input", out v)) cfg.LocalInput = v;
            if (GetVal(args, "--pad-vid-pid", out v)) cfg.PadVidPid = v;
            if (GetVal(args, "--online-target-frames", out v)) { int n; if (int.TryParse(v, out n)) cfg.OnlineTargetFrames = n; }
            if (GetVal(args, "--connect-timeout-ms", out v)) { int n; if (int.TryParse(v, out n)) cfg.ConnectTimeoutMs = n; }
            if (GetVal(args, "--input-script", out v)) cfg.InputScriptFile = v;
            if (GetVal(args, "--nav", out v)) cfg.Nav = v;
            if (GetVal(args, "--state-load-at", out v)) { int n; if (int.TryParse(v, out n)) cfg.StateLoadAt = n; }
            if (GetVal(args, "--state-load-path", out v)) cfg.StateLoadPath = v;
            if (GetVal(args, "--log-prefix", out v)) cfg.LogPrefix = v;
            cfg.NoSave = HasFlag(args, "--no-save");
            cfg.NoWait = HasFlag(args, "--no-wait");

            bool printEnv = HasFlag(args, "--print-env");
            bool launch = HasFlag(args, "--launch");
            if (printEnv)
            {
                foreach (KeyValuePair<string, string> kv in LauncherCore.BuildEnv(cfg, dir))
                    Console.WriteLine(kv.Key + "=" + kv.Value);
                return 0;
            }
            if (!launch)
            {
                Console.Error.WriteLine("usage: --print-env (dump assembled env) or --launch (start the runner)");
                return 2;
            }
            if (!cfg.NoSave)
                Ini.Write(Path.Combine(dir, "runner_config", "settings.ini"), LauncherCore.DesiredIni(cfg));
            Process p = LauncherCore.StartRunner(cfg, dir, true);
            Console.WriteLine("launched pid=" + p.Id + " seat=" + cfg.Seat + " online=" + cfg.Online);
            if (cfg.NoWait) return 0;
            p.WaitForExit();
            Console.WriteLine("runner exit=" + p.ExitCode);
            return p.ExitCode;
        }
    }

    internal sealed class MainForm : Form
    {
        private readonly string _dir;
        private RadioButton _rbOffline, _rbOnline;
        private ComboBox _cbSeat, _cbConn, _cbInput;
        private TextBox _tbPeer, _tbPort, _tbNatServer, _tbRoom, _tbPadVidPid;
        private NumericUpDown _nudDelay;
        private CheckBox _ckCharSync;
        private Button _btnSave, _btnLaunch;
        private Label _lblStatus;
        private TextBox _tbLog;

        internal MainForm(string dir)
        {
            _dir = dir;
            Text = "Hokuto Launcher - Hokuto no Ken online battle reproduction";
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new DSize(560, 620);
            BuildControls();
            var cfg = new LaunchConfig();
            LauncherCore.Prefill(cfg, dir);
            ApplyCfgToUi(cfg);
        }

        private void BuildControls()
        {
            int y = 12;
            var gbMode = new GroupBox { Text = "Launch mode", Location = new DPoint(12, y), Size = new DSize(536, 64) };
            _rbOffline = new RadioButton { Text = "Offline (single seat demo)", Location = new DPoint(16, 26), AutoSize = true, Checked = true };
            _rbOnline = new RadioButton { Text = "Online (2P battle)", Location = new DPoint(280, 26), AutoSize = true };
            gbMode.Controls.Add(_rbOffline);
            gbMode.Controls.Add(_rbOnline);
            Controls.Add(gbMode);
            y += 72;

            var gbOnline = new GroupBox { Text = "Online settings", Location = new DPoint(12, y), Size = new DSize(536, 208) };
            var lblSeat = new Label { Text = "Seat (host/join):", Location = new DPoint(16, 28), AutoSize = true };
            _cbSeat = new ComboBox { Location = new DPoint(180, 24), Size = new DSize(160, 23), DropDownStyle = ComboBoxStyle.DropDownList };
            _cbSeat.Items.AddRange(new object[] { "Seat 1 (Host)", "Seat 2 (Join)" });
            _cbSeat.SelectedIndex = 0;
            var lblConn = new Label { Text = "Connection:", Location = new DPoint(16, 62), AutoSize = true };
            _cbConn = new ComboBox { Location = new DPoint(180, 58), Size = new DSize(240, 23), DropDownStyle = ComboBoxStyle.DropDownList };
            _cbConn.Items.AddRange(new object[] { "Direct (peer IP / LAN)", "NAT auto (hole-punch / relay)" });
            _cbConn.SelectedIndex = 0;
            var lblPeer = new Label { Text = "Peer IP:", Location = new DPoint(16, 96), AutoSize = true };
            _tbPeer = new TextBox { Location = new DPoint(180, 92), Size = new DSize(200, 23), Text = "127.0.0.1" };
            var lblPort = new Label { Text = "Port:", Location = new DPoint(16, 130), AutoSize = true };
            _tbPort = new TextBox { Location = new DPoint(180, 126), Size = new DSize(80, 23), Text = "25500" };
            var lblNatSrv = new Label { Text = "NAT server (IP:PORT):", Location = new DPoint(16, 164), AutoSize = true };
            _tbNatServer = new TextBox { Location = new DPoint(180, 160), Size = new DSize(200, 23) };
            var lblRoom = new Label { Text = "Room:", Location = new DPoint(396, 164), AutoSize = true };
            _tbRoom = new TextBox { Location = new DPoint(452, 160), Size = new DSize(68, 23) };
            gbOnline.Controls.AddRange(new Control[] { lblSeat, _cbSeat, lblConn, _cbConn, lblPeer, _tbPeer, lblPort, _tbPort, lblNatSrv, _tbNatServer, lblRoom, _tbRoom });
            Controls.Add(gbOnline);
            y += 216;

            var gbSettings = new GroupBox { Text = "Settings (saved to runner_config\\settings.ini)", Location = new DPoint(12, y), Size = new DSize(536, 140) };
            var lblDelay = new Label { Text = "Frame delay (input delay):", Location = new DPoint(16, 28), AutoSize = true };
            _nudDelay = new NumericUpDown { Location = new DPoint(220, 24), Size = new DSize(60, 23), Minimum = 0, Maximum = 10, Value = 2 };
            _ckCharSync = new CheckBox { Text = "Charselect sync", Location = new DPoint(320, 26), AutoSize = true, Checked = true };
            var lblInput = new Label { Text = "Local input:", Location = new DPoint(16, 62), AutoSize = true };
            _cbInput = new ComboBox { Location = new DPoint(220, 58), Size = new DSize(140, 23), DropDownStyle = ComboBoxStyle.DropDownList };
            _cbInput.Items.AddRange(new object[] { "(runner default)", "script", "hid" });
            _cbInput.SelectedIndex = 0;
            var lblPad = new Label { Text = "Pad VID:PID:", Location = new DPoint(16, 96), AutoSize = true };
            _tbPadVidPid = new TextBox { Location = new DPoint(220, 92), Size = new DSize(120, 23) };
            gbSettings.Controls.AddRange(new Control[] { lblDelay, _nudDelay, _ckCharSync, lblInput, _cbInput, lblPad, _tbPadVidPid });
            Controls.Add(gbSettings);
            y += 148;

            _btnSave = new Button { Text = "Save settings", Location = new DPoint(12, y), Size = new DSize(120, 30) };
            _btnSave.Click += new EventHandler(OnSave);
            _btnLaunch = new Button { Text = "Launch", Location = new DPoint(144, y), Size = new DSize(120, 30) };
            _btnLaunch.Click += new EventHandler(OnLaunch);
            _lblStatus = new Label { Text = "Ready.", Location = new DPoint(276, y + 7), AutoSize = true };
            Controls.Add(_btnSave);
            Controls.Add(_btnLaunch);
            Controls.Add(_lblStatus);
            y += 40;

            _tbLog = new TextBox { Location = new DPoint(12, y), Size = new DSize(536, 120), Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, Font = new System.Drawing.Font("Consolas", 8f) };
            Controls.Add(_tbLog);

            _rbOnline.CheckedChanged += new EventHandler(OnModeChanged);
            _cbSeat.SelectedIndexChanged += new EventHandler(OnSeatChanged);
            _cbConn.SelectedIndexChanged += new EventHandler(OnModeChanged);
            OnModeChanged(this, EventArgs.Empty);
        }

        private void ApplyCfgToUi(LaunchConfig cfg)
        {
            _rbOnline.Checked = cfg.Online;
            _rbOffline.Checked = !cfg.Online;
            _cbSeat.SelectedIndex = cfg.Seat == 2 ? 1 : 0;
            _cbConn.SelectedIndex = cfg.NatAuto ? 1 : 0;
            _tbPeer.Text = cfg.PeerIp;
            _tbPort.Text = cfg.Port.ToString();
            _tbNatServer.Text = cfg.NatServer;
            _tbRoom.Text = cfg.Room;
            _nudDelay.Value = cfg.FrameDelay;
            _ckCharSync.Checked = cfg.CharSelectSync;
            _cbInput.SelectedIndex = cfg.LocalInput == "script" ? 1 : (cfg.LocalInput == "hid" ? 2 : 0);
            _tbPadVidPid.Text = cfg.PadVidPid;
        }

        private void OnModeChanged(object sender, EventArgs e)
        {
            bool online = _rbOnline.Checked;
            _cbSeat.Enabled = online;
            _cbConn.Enabled = online;
            _tbPeer.Enabled = online && _cbConn.SelectedIndex == 0;
            _tbPort.Enabled = online;
            _tbNatServer.Enabled = online && _cbConn.SelectedIndex == 1;
            _tbRoom.Enabled = online && _cbConn.SelectedIndex == 1;
            _nudDelay.Enabled = online;
            _ckCharSync.Enabled = online;
            _cbInput.Enabled = online;
            _tbPadVidPid.Enabled = online && _cbInput.SelectedIndex == 2;
        }

        private void OnSeatChanged(object sender, EventArgs e)
        {
            _tbPort.Text = (_cbSeat.SelectedIndex == 1) ? "25501" : "25500";
        }

        private LaunchConfig ReadUi()
        {
            var cfg = new LaunchConfig();
            cfg.Online = _rbOnline.Checked;
            cfg.Seat = _cbSeat.SelectedIndex == 1 ? 2 : 1;
            cfg.NatAuto = _cbConn.SelectedIndex == 1;
            cfg.PeerIp = _tbPeer.Text.Trim();
            int port;
            cfg.Port = int.TryParse(_tbPort.Text.Trim(), out port) && port > 0 ? port : (cfg.Seat == 2 ? 25501 : 25500);
            cfg.NatServer = _tbNatServer.Text.Trim();
            cfg.Room = _tbRoom.Text.Trim();
            cfg.FrameDelay = (int)_nudDelay.Value;
            cfg.CharSelectSync = _ckCharSync.Checked;
            cfg.LocalInput = _cbInput.SelectedIndex == 1 ? "script" : (_cbInput.SelectedIndex == 2 ? "hid" : "");
            cfg.PadVidPid = _tbPadVidPid.Text.Trim();
            return cfg;
        }

        private void OnSave(object sender, EventArgs e)
        {
            try
            {
                LaunchConfig cfg = ReadUi();
                Ini.Write(Path.Combine(_dir, "runner_config", "settings.ini"), LauncherCore.DesiredIni(cfg));
                _lblStatus.Text = "Settings saved to runner_config\\settings.ini";
                AppendLog("[save] settings.ini written (mode=" + (cfg.Online ? "online" : "offline") + ")");
            }
            catch (Exception ex)
            {
                _lblStatus.Text = "Save failed: " + ex.Message;
                MessageBox.Show(this, ex.Message, "Save failed", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void OnLaunch(object sender, EventArgs e)
        {
            try
            {
                LaunchConfig cfg = ReadUi();
                Ini.Write(Path.Combine(_dir, "runner_config", "settings.ini"), LauncherCore.DesiredIni(cfg));
                Process p = LauncherCore.StartRunner(cfg, _dir, false);
                _lblStatus.Text = "Launched (pid " + p.Id + "). Logs: none in GUI mode; use CLI for log capture.";
                AppendLog("[launch] pid=" + p.Id + " online=" + cfg.Online + " seat=" + cfg.Seat);
            }
            catch (Exception ex)
            {
                _lblStatus.Text = "Launch failed: " + ex.Message;
                MessageBox.Show(this, ex.Message, "Launch failed", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void AppendLog(string line)
        {
            if (_tbLog.TextLength > 0) _tbLog.AppendText("\r\n");
            _tbLog.AppendText(line);
        }
    }
}