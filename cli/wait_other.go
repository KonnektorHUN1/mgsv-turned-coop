//go:build !windows

package cli

// waitForProcess is only meaningful on Windows, where the game runs; elsewhere it never returns.
func waitForProcess(pid int) error {
	select {}
}
