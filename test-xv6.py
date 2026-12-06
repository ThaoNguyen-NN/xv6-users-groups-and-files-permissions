#!/usr/bin/env python3
# python script that tests xv6 without having to boot it and type to its shell
#
# ./test-xv6.py usertests  (runs usertests)
# ./test-xv6.py -q usertests (runs the quick tests of usertests)
# ./test-xv6.py crash  (runs the crash tests)
# ./test-xv6.py log (runs the log crash test)

import argparse, os, inspect, re, signal, subprocess, sys, time
from subprocess import run
# Doc mat khau mau tu mot nguon du lieu duy nhat.
def load_passwords():
    passwords = {}

    with open("etc/passwd.in", "r", encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\r\n")

            if not line or line.startswith("#"):
                continue

            name, password, uid, gid = line.split(":")
            passwords[name] = password

    return passwords


PASSWORDS = load_passwords()
sys.stdout.reconfigure(line_buffering=True)

parser = argparse.ArgumentParser()
parser.add_argument('testrex', help="test name or regular expression")
parser.add_argument("-q", action='store_true', help="usertests quick")
args = parser.parse_args()

class QEMU(object):

    def __init__(self, reset=False):
        if reset:
            self.build_xv6()
            self.reset_fs()
        q = ["make", "qemu"]
        self.proc = subprocess.Popen(q, stdin=subprocess.PIPE,
                                      stdout=subprocess.PIPE,
                                      stderr=subprocess.STDOUT)
        os.set_blocking(self.proc.stdout.fileno(), False)
        self.output = ""
        self.outbytes = bytearray()
        self.reported = 0
        time.sleep(1)

    def reset_fs(self):
        try:
            run(["rm", "-f", "fs.img"], check=True)
            run(["make", "fs.img"], check=True)
        except subprocess.CalledProcessError as e:
            print(f"Command failed with exit code {e.returncode}")

    def build_xv6(self):
        try:
            run(["make", "kernel/kernel"], check=True)
        except subprocess.CalledProcessError as e:
            print(f"Command failed with exit code {e.returncode}")

    def save_output(self):
      try:
        with open("test-xv6.out", "w") as f:
            f.write(self.output)
            f.close()
      except OSError as e:
        print("Provided a bad results path. Error:", e)

    def cmd(self, c):
        if isinstance(c, str):
            c = c.encode('utf-8')
        self.proc.stdin.write(c)
        self.proc.stdin.flush()

    def crash(self):
        ps = run(['ps', '-opid', '--no-headers', '--ppid', str(self.proc.pid)], stdout=subprocess.PIPE, encoding='utf8')
        kids = [int(line) for line in ps.stdout.splitlines()]
        if len(kids) == 0:
            print("no qemu")
            sys.exit(1)
        print("kill", kids[0])
        os.kill(kids[0], signal.SIGKILL)

    def login(self):
        self.monitor(r'login:', timeout=30)
        self.cmd("root\n")

        self.monitor(r'Password:', timeout=10)
        self.cmd(PASSWORDS["root"] + "\n")
        self.monitor(r'\$ ', timeout=10)

    @classmethod
    def start_shell(cls, reset=False):
        q = cls(reset)
        q.login()
        return q

    def stop(self):
        self.proc.terminate()

    def read(self):
        while True:
            try:
                buf = os.read(self.proc.stdout.fileno(), 4096)
            except BlockingIOError:
                break
            if len(buf) == 0:  # qemu exited
                break
            self.outbytes.extend(buf)
        self.output = self.outbytes.decode("utf-8", "replace")

    def lines(self):
        return self.output.splitlines()

    def error(self, *regexps):
        print("FAIL: match failed", regexps)
        print("--- last lines of output ---")
        print("\n".join(self.lines()[-15:]))
        self.save_output()
        self.stop()
        sys.exit(1)

    def match(self, *regexps, exit=True):
        found = False
        for line in self.lines():
            if any(re.match(r, line) for r in regexps):
                print(line)
                found = True
        if not found and exit:
            self.error(*regexps)
        return found

    # Print the lines matching regexp that have arrived since the last
    # call.  A trailing partial line is left for the next call, so that
    # each line is printed once, after all of it has been read.
    def progress(self, regexp):
        end = self.output.rfind("\n") + 1
        if end <= self.reported:
            return
        for line in self.output[self.reported:end].splitlines():
            if re.match(regexp, line):
                print(line)
        self.reported = end

    def monitor(self, *regexps, progress="", timeout):
        deadline = time.time() + timeout
        while True:
            time.sleep(1)
            timeleft = deadline - time.time()
            if timeleft < 0:
                self.error(*regexps)
            self.read()
            if progress:
                self.progress(progress)
            if self.match(*regexps, exit=False):
                return

    def count(self, regexp):
        self.read()
        return sum(1 for line in self.lines() if re.match(regexp, line))

    def expect_new(self, regexp, since, timeout=10):
        deadline = time.time() + timeout
        while time.time() < deadline:
            time.sleep(0.5)
            if self.count(regexp) > since:
                return
        self.error(regexp)

# Send a line and wait for a NEW output line matching regexp.
def send(q, command, regexp, timeout=10):
    n = q.count(regexp)
    q.cmd(command)
    q.expect_new(regexp, n, timeout)


# Send ONE shell command and wait for the shell's next prompt.
def shell_cmd(q, command, timeout=10):
    n = q.count(r'\$ ')
    q.cmd(command)
    q.expect_new(r'\$ ', n, timeout)


# Run a shell command and require a NEW output line matching regexp.
def step(q, command, regexp, timeout=10):
    n = q.count(regexp)
    shell_cmd(q, command, timeout)
    if q.count(regexp) <= n:
        q.error(regexp)

def crash_log():
    q = QEMU.start_shell(True)
    q.cmd("logstress f0 f1 f2 f3 f4 f5\n")
    time.sleep(2)
    q.crash()
    q.stop()

def recover_log():
    q = QEMU()
    time.sleep(2)
    q.read()
    ok = q.match('^recovering', exit=False)
    if ok:
        q.login()
        q.cmd("ls\n")
        q.monitor('f5', timeout=30)
    q.stop()
    return ok

def forphan():
    q = QEMU.start_shell(True)
    q.cmd("forphan\n")
    q.monitor('wait', timeout=30)
    q.crash()
    q.stop()

def dorphan():
    q = QEMU.start_shell(True)
    q.cmd("dorphan\n")
    q.monitor('wait', timeout=30)
    q.crash()
    q.stop()

def recover_orphan():
    q = QEMU()
    q.monitor('^ireclaim', timeout=30)
    q.stop()

def test_log():
    print("Test recovery of log")
    for i in range(20):
        crash_log()
        ok = recover_log()
        if ok:
            print("OK")
            return
        print("log attempt ", i+1)
    print("FAIL")
    sys.exit(1)

def test_forphan():
    print("Test recovery of an orphaned file")
    forphan()
    recover_orphan()
    print("OK")

def test_dorphan():
    print("Test recovery of an orphaned file")
    dorphan()
    recover_orphan()
    print("OK")

def test_crash():
    test_log()
    test_forphan()
    test_dorphan()

def test_usertests(test=""):
    timeout = 600
    opt = ""
    if args.q:
        opt = " -q"
        timeout = 300
    elif test != "":
        opt += " " + test
    q = QEMU.start_shell(True)
    q.cmd("usertests" + opt + "\n")
    q.monitor('^ALL TESTS PASSED', progress='test', timeout=timeout)
    q.stop()

def test_pwdtest():
    q = QEMU.start_shell(True)
    q.cmd("pwdtest\n")
    q.monitor("^pwdtest: ALL PASSED", timeout=30)
    q.stop()

def test_nopasswd():
    run(["rm", "-f", "fs.img"], check=True)
    run(["make", "fs.img"], check=True)
    with open("fs.img", "rb") as f:
        data = f.read()
    bad = [n for n, pw in PASSWORDS.items() if pw.encode() in data]
    if bad:
        print("FAIL: plaintext password found in fs.img for:", ", ".join(bad))
        sys.exit(1)
    print("PASS: no plaintext password in fs.img")

def test_uidtest():
    q = QEMU.start_shell(True)
    q.cmd("uidtest\n")
    q.monitor("^uidtest: ALL PASSED", timeout=30)
    q.stop()

def test_metatest():
    q = QEMU.start_shell(True)
    q.cmd("metatest\n")
    q.monitor("^metatest: ALL PASSED", timeout=30)
    q.stop()

def test_accesstest():
    q = QEMU.start_shell(True)
    q.cmd("accesstest\n")

    q.monitor(
        "^ALL TESTS PASSED",
        progress=r"^(FILE|DIR|===|Total:|Passed:|Failed:)",
        timeout=30
    )

    # Save the complete QEMU output, including all matrix cases.
    q.save_output()
    q.stop()

def test_negtest():
    q = QEMU.start_shell(True)
    q.cmd("negtest\n")
    q.monitor("^negtest: ALL PASSED", timeout=60)
    q.stop()

def test_privtest():
    q = QEMU.start_shell(True)
    q.cmd("privtest\n")
    q.monitor("^privtest: ALL PASSED", timeout=60)
    q.stop()

def test_createtest():
    q = QEMU.start_shell(True)
    q.cmd("createtest\n")
    q.monitor("^createtest: ALL PASSED", timeout=30)
    q.stop()

def test_ugp23test():
    q = QEMU.start_shell(True)
    q.cmd("ugp23test\n")
    q.monitor("^UGP-23: ALL TESTS PASSED", timeout=30)
    q.stop()

def test_ugp36test():
    q = QEMU.start_shell(True)
    q.cmd("ugp36test\n")
    q.monitor("^UGP-36: ALL TESTS PASSED", timeout=30)
    q.stop()

def test_edgecasetest():
    q = QEMU.start_shell(True)
    q.cmd("edgecasetest\n")

    q.monitor(
        r"^UGP-44 PART1: (ALL PASSED|FAILED)$",
        progress=r"^(PASSWD|SETUID|SETGID|CHOWN|===|Total:|Passed:|Failed:)",
        timeout=60
    )

    q.save_output()
    passed = "UGP-44 PART1: ALL PASSED" in q.output
    q.stop()

    if not passed:
        sys.exit(1)

def test_diredgetest():
    q = QEMU.start_shell(True)
    q.cmd("diredgetest\n")

    q.monitor(
        r"^UGP-44 DIR: (ALL PASSED|FAILED)$",
        progress=r"^(DIR|LINK|===|Total:|Passed:|Failed:)",
        timeout=60
    )

    q.save_output()
    passed = "UGP-44 DIR: ALL PASSED" in q.output
    q.stop()

    if not passed:
        sys.exit(1)

def test_pathedgetest():
    q = QEMU.start_shell(True)
    q.cmd("pathedgetest\n")

    q.monitor(
        r"^UGP-44 PATH: (ALL PASSED|FAILED)$",
        progress=r"^(PATH|CWD|===|Total:|Passed:|Failed:)",
        timeout=120
    )

    q.save_output()
    passed = "UGP-44 PATH: ALL PASSED" in q.output
    q.stop()

    if not passed:
        sys.exit(1)

def test_chmodedgetest():
    q = QEMU.start_shell(True)
    q.cmd("chmodedgetest\n")

    q.monitor(
        r"^UGP-44 CHMOD: (ALL PASSED|FAILED)$",
        progress=r"^(CHMOD|===|Total:|Passed:|Failed:)",
        timeout=60
    )

    q.save_output()
    passed = "UGP-44 CHMOD: ALL PASSED" in q.output
    q.stop()

    if not passed:
        sys.exit(1)
# login: wrong password is refused, then the right one gives alice's shell.
def test_login():
    q = QEMU(True)
    q.monitor(r'login:', timeout=30)
    logins = q.count(r'login:')
    send(q, "alice\n", r'Password:')
    send(q, "wrongpassword\n", r'Login incorrect')
    q.expect_new(r'login:', logins)
    send(q, "alice\n", r'Password:')
    send(q, PASSWORDS["alice"] + "\n", r'\$ ')
    step(q, "whoami\n", r'^alice \(uid=1000 gid=100\)')
    q.stop()

# su: root needs no password, a normal user needs the target's password.
def test_su():
    q = QEMU.start_shell(True)

    shell_cmd(q, "su alice\n")
    step(q, "whoami\n", r'^alice \(uid=1000 gid=100\)')
    step(q, "id\n", r'^uid=1000 gid=100 ruid=1000')

    # Bob cần nhập mật khẩu
    send(q, "su bob\n", r'Password:')
    send(q, PASSWORDS["bob"] + "\n", r'\$ ')
    step(q, "whoami\n", r'^bob \(uid=1002 gid=200\)')

    # Carol cần nhập mật khẩu, từ chối mật khẩu sai
    send(q, "su carol\n", r'Password:')
    step(q, "wrongpassword\n",  r'^su: Authentication failed')
    step(q, "whoami\n", r'^bob \(uid=1002 gid=200\)')
    q.stop()

# chmod and chown commands: root can change a file, another user cannot.
def test_chmod_chown():
    q = QEMU.start_shell(True)
    shell_cmd(q, "echo hello > /cmtest\n")
    shell_cmd(q, "chmod 600 /cmtest\n")
    step(q, "ls /cmtest\n", r'^cmtest +rw------- uid=0 gid=0')
    shell_cmd(q, "chown bob /cmtest\n")
    step(q, "ls /cmtest\n", r'^cmtest +rw------- uid=1002 gid=200')
    shell_cmd(q, "su alice\n")
    step(q, "chmod 777 /cmtest\n", r'^chmod: cannot change /cmtest')
    step(q, "chown alice /cmtest\n", r'^chown: cannot change /cmtest')
    shell_cmd(q, "exit\n")
    step(q, "ls /cmtest\n", r'^cmtest +rw------- uid=1002 gid=200')
    shell_cmd(q, "rm /cmtest\n")
    q.stop()

def test_persistence():
    print("Test filesystem metadata persistence after reboot")

    evidence = "docs/weekly/W07/evidence/ownership-reboot-pass.log"

    # First boot: reset filesystem and prepare test objects.
    q = QEMU.start_shell(True)
    q.cmd("persisttest prepare\n")
    q.monitor(r"^persisttest: PREPARE (PASSED|FAILED)", timeout=30)

    prepare_output = q.output
    prepare_ok = "persisttest: PREPARE PASSED" in prepare_output

    with open(evidence, "w") as f:
        f.write("=== FIRST BOOT: PREPARE ===\n")
        f.write(prepare_output)
        f.write("\n")

    q.stop()

    if not prepare_ok:
        print("FAIL: persistence preparation")
        sys.exit(1)

    # Second boot: reuse the existing fs.img without resetting it.
    q = QEMU.start_shell(False)
    q.cmd("persisttest verify\n")
    q.monitor(r"^persisttest: VERIFY (PASSED|FAILED)", timeout=30)

    verify_output = q.output
    verify_ok = "persisttest: VERIFY PASSED" in verify_output

    with open(evidence, "a") as f:
        f.write("\n=== SECOND BOOT: VERIFY ===\n")
        f.write(verify_output)
        f.write("\n")

    q.stop()

    if not verify_ok:
        print("FAIL: metadata did not persist after reboot")
        sys.exit(1)

    print("PASS: metadata persisted after reboot")

def main():
    print(args)
    rex = r'%s' % args.testrex
    funcs = [(obj,name) for name,obj in inspect.getmembers(sys.modules[__name__]) 
                     if (inspect.isfunction(obj) and 
                         name.startswith('test'))]
    none = True
    for (f,n) in funcs:
        if re.search(rex, n):
            none = False
            f()
    if none:
        test_usertests(test=args.testrex)

main()
