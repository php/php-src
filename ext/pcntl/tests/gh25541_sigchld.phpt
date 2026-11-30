--TEST--
GH-25541 (SIGCHLD re-routed from a thread that never ran PHP keeps its siginfo on Linux)
--EXTENSIONS--
pcntl
posix
zend_test
--SKIPIF--
<?php
if (!function_exists('zend_test_start_foreign_thread')) die('skip ZTS only');
if (PHP_OS !== 'Linux') die('skip only Linux keeps the siginfo of a re-routed signal');
?>
--FILE--
<?php
$info = null;
pcntl_signal(SIGCHLD, function ($signo, $siginfo) use (&$info) {
    $info = $siginfo;
});

/* The foreign thread inherits this mask, so it does not block SIGCHLD. */
zend_test_start_foreign_thread();
pcntl_sigprocmask(SIG_BLOCK, [SIGCHLD]);

$pid = pcntl_fork();
if ($pid === 0) {
    exit(7);
}
usleep(100000);
pcntl_sigprocmask(SIG_UNBLOCK, [SIGCHLD]);
for ($wait = 0; !$info && $wait < 500; $wait++) {
    pcntl_signal_dispatch();
    usleep(10000);
}
var_dump($info['pid'] === $pid, $info['code'] === CLD_EXITED, $info['status'] === 7);
var_dump(pcntl_waitpid($pid, $status) === $pid, pcntl_wexitstatus($status));
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
int(7)
