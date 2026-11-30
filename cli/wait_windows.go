//go:build windows

package cli

import "syscall"

const synchronize = 0x00100000 // SYNCHRONIZE access right

// waitForProcess blocks until the process with the given id exits.
func waitForProcess(pid int) error {
	h, err := syscall.OpenProcess(synchronize, false, uint32(pid))
	if err != nil {
		return err
	}
	defer syscall.CloseHandle(h)
	_, err = syscall.WaitForSingleObject(h, syscall.INFINITE)
	return err
}
