// The icon next to the clock. It opens the dashboard, and starts and stops the server.
// With --open it opens the dashboard right away. The Start menu does that.
using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Net;
using System.Reflection;
using System.Threading;
using System.Windows.Forms;

static class Server
{
    static readonly string Folder = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), "NetStick");

    public static readonly string LogFile = Path.Combine(Folder, "netstick.log");

    /// <summary>Get the address of the dashboard.</summary>
    /// <returns>The address, or null if the server never started</returns>
    public static Uri GetAddress()
    {
        try
        {
            Uri address = new Uri(File.ReadAllText(Path.Combine(Folder, "address.txt")).Trim());
            return address.Scheme == "http" && address.IsLoopback ? address : null;
        }
        catch (IOException) { return null; }
        catch (UnauthorizedAccessException) { return null; }
        catch (UriFormatException) { return null; }
    }

    /// <summary>Check if the server answers.</summary>
    public static bool IsRunning()
    {
        Uri address = GetAddress();
        if (address == null) return false;
        try
        {
            HttpWebRequest request = WebRequest.CreateHttp(new Uri(address, "/api/health"));
            request.Proxy = null;
            request.Timeout = 3000;
            using (HttpWebResponse response = (HttpWebResponse)request.GetResponse())
            {
                return response.StatusCode == HttpStatusCode.OK;
            }
        }
        catch (WebException) { return false; }
    }

    /// <summary>Start the server, and wait until it answers.</summary>
    /// <returns>false if it doesn't start</returns>
    public static bool Start()
    {
        return RunTask("/Run") && WaitUntil(true);
    }

    /// <summary>Stop the server. It starts again with the computer.</summary>
    /// <returns>false if it doesn't stop</returns>
    public static bool Stop()
    {
        return RunTask("/End") && WaitUntil(false);
    }

    /// <summary>Start or end the task that runs the server. The installer lets everyone on this computer do that.</summary>
    static bool RunTask(string action)
    {
        ProcessStartInfo start = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "schtasks.exe"), action + " /TN NetStick");
        start.UseShellExecute = false;
        start.CreateNoWindow = true;
        using (Process process = Process.Start(start))
        {
            process.WaitForExit();
            return process.ExitCode == 0;
        }
    }

    static bool WaitUntil(bool running)
    {
        for (int tries = 0; tries < 60; tries++)
        {
            if (IsRunning() == running) return true;
            Thread.Sleep(500);
        }
        return false;
    }
}

class TrayIcon : ApplicationContext
{
    readonly Icon runningIcon = LoadIcon("running.ico");
    readonly Icon stoppedIcon = LoadIcon("stopped.ico");
    readonly NotifyIcon icon = new NotifyIcon();
    readonly ContextMenuStrip menu = new ContextMenuStrip();
    readonly ToolStripMenuItem state = new ToolStripMenuItem();
    readonly ToolStripMenuItem open = new ToolStripMenuItem("Open NetStick");
    readonly ToolStripMenuItem settings = new ToolStripMenuItem("Settings");
    readonly ToolStripMenuItem stop = new ToolStripMenuItem("Stop server");
    readonly ToolStripMenuItem start = new ToolStripMenuItem("Start server");
    readonly SynchronizationContext window;

    public TrayIcon()
    {
        // Results from other threads go back to the thread of the menu.
        window = new WindowsFormsSynchronizationContext();

        state.Enabled = false;
        open.Font = start.Font = new Font(menu.Font, FontStyle.Bold);
        open.Click += delegate { OpenDashboard(""); };
        settings.Click += delegate { OpenDashboard("#settings"); };
        stop.Click += delegate { Change(Server.Stop, "NetStick doesn't stop."); };
        start.Click += delegate { Change(Server.Start, "NetStick doesn't start."); };
        ToolStripMenuItem quit = new ToolStripMenuItem("Quit");
        quit.Click += delegate { Quit(); };
        menu.Items.AddRange(new ToolStripItem[] { state, new ToolStripSeparator(), open, settings, start, stop, new ToolStripSeparator(), quit });
        menu.ShowImageMargin = false;

        icon.ContextMenuStrip = menu;
        icon.MouseUp += ShowMenuOnLeftClick;
        icon.DoubleClick += delegate { menu.Close(); OpenDashboard(""); };
        Show(Server.IsRunning());
        icon.Visible = true;

        Thread watcher = new Thread(Watch);
        watcher.IsBackground = true;
        watcher.Start();
    }

    /// <summary>Open the dashboard in the browser. Starts the server if it is stopped.</summary>
    /// <param name="page">The page to open, or an empty text</param>
    public void OpenDashboard(string page)
    {
        Change(delegate
        {
            if (!Server.IsRunning() && !Server.Start()) return false;
            // Somebody who still has to choose a password needs the setup code in the address.
            Uri address = Server.GetAddress();
            Process.Start(address.Fragment == "" ? address.AbsoluteUri + page : address.AbsoluteUri);
            return true;
        }, "NetStick doesn't start.");
    }

    /// <summary>Stop the server and remove the icon. Both come back with the Start menu, or with the computer.</summary>
    void Quit()
    {
        Change(delegate
        {
            if (Server.IsRunning() && !Server.Stop()) return false;
            window.Post(delegate { ExitThread(); }, null);
            return true;
        }, "NetStick doesn't stop.");
    }

    public void Show(bool running)
    {
        state.Text = running ? "The server is running" : "The server is stopped.\nYour sticks don't sync now.";
        open.Visible = settings.Visible = stop.Visible = running;
        start.Visible = !running;
        icon.Icon = running ? runningIcon : stoppedIcon;
        icon.Text = running ? "NetStick" : "NetStick is stopped";
    }

    protected override void ExitThreadCore()
    {
        icon.Visible = false;
        base.ExitThreadCore();
    }

    static Icon LoadIcon(string name)
    {
        using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
        {
            return new Icon(stream, SystemInformation.SmallIconSize);
        }
    }

    /// <summary>Keep the icon up to date.</summary>
    void Watch()
    {
        while (true)
        {
            bool running = Server.IsRunning();
            window.Post(delegate { Show(running); }, null);
            Thread.Sleep(5000);
        }
    }

    /// <summary>Do something with the server without blocking the menu. Shows a message if it fails.</summary>
    void Change(Func<bool> action, string problem)
    {
        ThreadPool.QueueUserWorkItem(delegate
        {
            bool ok = action();
            bool running = Server.IsRunning();
            window.Post(delegate
            {
                Show(running);
                if (!ok) MessageBox.Show(problem + " You can find the reason in " + Server.LogFile, "NetStick", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }, null);
        });
    }

    /// <summary>Show the menu with the left button too. Windows only does that for the right one.</summary>
    void ShowMenuOnLeftClick(object sender, MouseEventArgs click)
    {
        if (click.Button != MouseButtons.Left) return;
        typeof(NotifyIcon).GetMethod("ShowContextMenu", BindingFlags.Instance | BindingFlags.NonPublic).Invoke(icon, null);
    }
}

static class Program
{
    [STAThread]
    static void Main(string[] arguments)
    {
        bool first;
        bool open = Array.IndexOf(arguments, "--open") >= 0;
        using (new Mutex(true, "NetStick", out first))
        {
            Application.EnableVisualStyles();
            if (!first)
            {
                // There is an icon already, so only open the dashboard.
                if (open && (Server.IsRunning() || Server.Start())) Process.Start(Server.GetAddress().AbsoluteUri);
                return;
            }
            TrayIcon tray = new TrayIcon();
            if (open) tray.OpenDashboard("");
            Application.Run(tray);
        }
    }
}
