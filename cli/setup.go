package cli

import (
	"bufio"
	"dynamite/config"
	"dynamite/installer"
	"dynamite/masterserver"
	"fmt"
	"io"
	"log/slog"
	"net"
	"os"
	"path/filepath"
	"strconv"
	"strings"

	"github.com/unknown321/fuse/steamid"
)

// ServerExe is where setup puts a copy of this program. The hook (dinput8.dll) starts it in the background with
// -server when the game starts, so the local master server runs without a console window or a web page.
var ServerExe = filepath.Join("dynamite", "dynamite-server.exe")

const masterServerAddress = "127.0.0.1:6667"

var stdin = bufio.NewReader(os.Stdin)

func ask(prompt string) string {
	fmt.Print(prompt)
	line, _ := stdin.ReadString('\n')
	return strings.TrimSpace(line)
}

func waitEnter() {
	ask("Press Enter to close this window.")
}

// runSetup is what a double-click on the exe does: a small console menu instead of the web page.
func runSetup(conf *config.Config) {
	fmt.Println()
	fmt.Println("=== MGSV Turned Co-op setup ===")
	fmt.Println()
	if conf.Dynamite.Installed {
		fmt.Println("The mod is installed in this game folder.")
	} else {
		fmt.Println("The mod is not installed in this game folder yet.")
	}
	fmt.Println()
	fmt.Println("  1) Install or update the mod (also changes host / client)")
	fmt.Println("  2) Uninstall the mod")
	fmt.Println("  3) Exit")
	fmt.Println()

	switch ask("Choose 1, 2 or 3: ") {
	case "1":
		setupInstall(conf)
	case "2":
		setupUninstall(conf)
	default:
		return
	}
	waitEnter()
}

func setupInstall(conf *config.Config) {
	fmt.Println()
	role := "client (joins the host)"
	if conf.Coop.Host {
		role = "host"
	}
	fmt.Printf("Current role: %s\n", role)
	fmt.Println("With a Steam invite the role is set automatically (whoever invites hosts); this is only the default.")
	switch strings.ToLower(ask("Are you the host? Type y for host, n for client, or press Enter to keep: ")) {
	case "y", "yes":
		conf.Coop.Host = true
	case "n", "no":
		conf.Coop.Host = false
	}

	if !conf.Coop.Host {
		for {
			cur := "none"
			if conf.Coop.HostSteamID != 0 {
				cur = strconv.FormatUint(conf.Coop.HostSteamID, 10)
			}
			fmt.Println()
			fmt.Printf("Host's Steam ID (17 digits, starts with 7656). Current: %s\n", cur)
			fmt.Println("The host finds it in Steam: click the account name at the top right, Account details.")
			fmt.Println("Only needed if you don't use Steam invites.")
			in := ask("Type it, or press Enter to keep the current one / skip: ")
			if in == "" {
				break
			}
			id, err := strconv.ParseUint(in, 10, 64)
			if err == nil {
				err = steamid.Validate(id)
			}
			if err != nil {
				fmt.Println("That is not a valid Steam ID, try again.")
				continue
			}
			conf.Coop.HostSteamID = id
			break
		}
	}

	// Steam invites: master key + Right arrow opens the invite dialog
	conf.EnsureInviteKey()

	// no web page and no console window from now on: the game starts the local server itself
	conf.Dynamite.SkipConfig = true
	conf.Dynamite.DocsRead = true

	fmt.Println()
	fmt.Println("Installing, this takes about half a minute...")
	if err := installer.Install(conf); err != nil {
		slog.Error("install", "error", err.Error())
		fmt.Println()
		fmt.Println("Install FAILED:", err.Error())
		return
	}
	if err := copySelf(ServerExe); err != nil {
		slog.Error("copy server exe", "error", err.Error())
		fmt.Println()
		fmt.Println("Install FAILED: cannot copy the background server:", err.Error())
		return
	}

	fmt.Println()
	fmt.Println("Done. Start the game from Steam (Play) as usual; the mod starts with it.")
	fmt.Println("You don't need to run this program again until the next update.")
}

func setupUninstall(conf *config.Config) {
	fmt.Println()
	if ask("Remove the mod from this game folder? Type y to confirm: ") != "y" {
		fmt.Println("Nothing changed.")
		return
	}
	if err := installer.Uninstall(); err != nil {
		fmt.Println("Uninstall FAILED:", err.Error())
		return
	}
	_ = os.Remove(ServerExe)
	conf.Dynamite.Installed = false
	conf.Dynamite.Version = 0
	if err := conf.Save(); err != nil {
		slog.Warn("save config after uninstall", "error", err.Error())
	}
	fmt.Println()
	fmt.Println("Done. The game's original data file is back and the mod's DLL is removed.")
	fmt.Println("Your normal saves were not touched. To be completely clean, use Steam: right-click the game,")
	fmt.Println("Properties, Installed Files, Verify integrity of game files.")
}

func copySelf(dst string) error {
	src, err := os.Executable()
	if err != nil {
		return err
	}
	if abs, _ := filepath.Abs(dst); strings.EqualFold(abs, src) {
		return nil
	}
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	if err = os.MkdirAll(filepath.Dir(dst), 0755); err != nil {
		return err
	}
	tmp := dst + ".tmp"
	out, err := os.Create(tmp)
	if err != nil {
		return err
	}
	if _, err = io.Copy(out, in); err != nil {
		_ = out.Close()
		return err
	}
	if err = out.Close(); err != nil {
		return err
	}
	return os.Rename(tmp, dst)
}

// runServer is the background mode the hook starts with the game: only the local master server, no window,
// logging to dynamite/server.log. It exits when the game process exits.
func runServer(conf *config.Config, gamePid int) {
	if !conf.Dynamite.UseLocalMasterServer {
		slog.Info("UseLocalMasterServer is off, nothing to do")
		return
	}

	if serverRunning() {
		slog.Info("master server address busy, another server is already running", "address", masterServerAddress)
		return
	}

	masterserver.Run()

	if gamePid <= 0 {
		slog.Info("no game pid given, running until stopped")
		select {}
	}
	slog.Info("waiting for the game to exit", "pid", gamePid)
	if err := waitForProcess(gamePid); err != nil {
		slog.Error("cannot watch the game process, exiting", "pid", gamePid, "error", err.Error())
		return
	}
	slog.Info("game exited, stopping")
}

// serverRunning reports whether something already listens on the local master server address.
func serverRunning() bool {
	ln, err := net.Listen("tcp", masterServerAddress)
	if err != nil {
		return true
	}
	_ = ln.Close()
	return false
}
