import os
import select
import signal
import subprocess
import tempfile
import time
import unittest

from base_test import BaseShellTest


class TestShellBasics(BaseShellTest):
    def test_empty_command(self):
        self.execute("", "")

    def test_simple_echo(self):
        self.execute("echo hello", "hello")
        self.execute(" echo    hello  world", "hello world")

    def test_multiple_commands(self):
        self.execute("echo hello\necho world", "hello\nworld")

    def test_file_operations(self):
        self.add_test_file("./foo")

        self.execute("touch ./foo", "")
        self.assertTrue(os.path.exists("./foo"))
        self.execute("rm ./foo", "")
        self.assertFalse(os.path.exists("./foo"))

    def test_multiple_file_operations(self):
        self.add_test_file("./bar")

        self.execute("touch ./bar\ncat ./bar\nwc -c bar\nrm ./bar", "0 bar")
        self.assertFalse(os.path.exists("./bar"))

    def test_stdin_interaction(self):
        self.execute("cat\nhello\nworld", "hello\nworld")

    def test_nested_shells(self):
        self.execute("./shell\necho hi\n./shell\necho hello", "hi\nhello")

    def test_invalid_paths(self):
        self.execute("cat /sys/proc/foo/bar", "")
        self.execute("foobar", "Command not found")

    def test_logical_and_sequence_operators(self):
        self.execute("true && echo yes", "yes")
        self.execute("false && echo no", "")
        self.execute("false || echo fallback", "fallback")
        self.execute("true || echo no", "")
        self.execute("false; echo always", "always")

    def test_operators_inside_quotes_are_arguments(self):
        self.execute('echo "left && right; still one command"',
                     "left && right; still one command")

    def test_ulimit_sets_and_reports_soft_fsize_in_bytes(self):
        self.execute("ulimit -Sf 100\nulimit -Sf", "soft limit: 100")

    @unittest.skipIf(os.geteuid() == 0, "root may be allowed to raise hard limits")
    def test_ulimit_cannot_raise_hard_fsize_limit(self):
        self.execute(
            "ulimit -Sf 100\n"
            "ulimit -Hf 200\n"
            "ulimit -f 300\n"
            "ulimit -Hf",
            "hard limit: 200",
        )

    def test_ulimit_fsize_limits_child_output(self):
        descriptor, filename = tempfile.mkstemp(prefix="vtsh-fsize-")
        os.close(descriptor)
        self.add_test_file(filename)
        os.remove(filename)

        self.execute(
            f"ulimit -Sf 100\n"
            f"dd if=/dev/zero of={filename} bs=1 count=200 status=none",
            "",
        )
        self.assertEqual(os.path.getsize(filename), 100)

    def test_background_returns_prompt_and_reaps_child(self):
        project_root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
        binary_path = os.path.join(project_root, "build", "bin", "vtsh")
        process = subprocess.Popen(
            [binary_path],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            bufsize=0,
            start_new_session=True,
        )

        def read_prompt(timeout=2):
            output = bytearray()
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                ready, _, _ = select.select(
                    [process.stdout], [], [], max(0, deadline - time.monotonic())
                )
                if not ready:
                    continue
                chunk = os.read(process.stdout.fileno(), 4096)
                if not chunk:
                    break
                output.extend(chunk)
                if b"vtsh> " in output:
                    return bytes(output)
            self.fail(f"timed out waiting for vtsh prompt; output={output!r}")

        try:
            self.assertIn(b"vtsh> ", read_prompt())

            started = time.monotonic()
            process.stdin.write(b"sleep 0.8 &\n")
            process.stdin.flush()
            self.assertIn(b"vtsh> ", read_prompt())
            self.assertLess(time.monotonic() - started, 0.5)

            process.stdin.write(b"echo foreground\n")
            process.stdin.flush()
            foreground_output = read_prompt().decode()
            self.assertIn("foreground\n", foreground_output)

            # Keep vtsh alive until the background job has finished and SIGCHLD
            # has had an opportunity to reap its wrapper process.
            process.stdin.write(b"sleep 0.9\n")
            process.stdin.flush()
            read_prompt(timeout=2)

            process.stdin.write(
                f"ps -o stat= --ppid {process.pid}\n".encode()
            )
            process.stdin.flush()
            child_states = read_prompt().decode()
            self.assertFalse(
                any(line.strip().startswith("Z") for line in child_states.splitlines()),
                child_states,
            )

            process.stdin.write(b"exit\n")
            process.stdin.flush()
            self.assertEqual(process.wait(timeout=2), 0)
        finally:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            if process.poll() is None:
                process.wait(timeout=2)

