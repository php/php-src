--TEST--
GH-25541 (SIGSEGV sent to a thread that never ran PHP is handled or kills the process, never dropped)
--EXTENSIONS--
pcntl
posix
zend_test
--SKIPIF--
<?php
if (!function_exists('zend_test_raise_on_foreign_thread')) die('skip ZTS only');
if (!in_array(PHP_OS, ['Linux', 'Darwin', 'FreeBSD'], true)) die('skip signals are not re-routed on this platform');
if (getenv('SKIP_ASAN')) die('skip ASAN keeps its own SIGSEGV handler');
?>
--FILE--
<?php
/* Linux and FreeBSD tell pthread_kill() from a fault and re-route it. macOS
 * reports it as a fault, which takes its default action. */
$pid = pcntl_fork();
if ($pid === 0) {
    $handled = false;
    pcntl_signal(SIGSEGV, function () use (&$handled) {
        $handled = true;
    });
    zend_test_raise_on_foreign_thread(SIGSEGV);
    for ($wait = 0; !$handled && $wait < 500; $wait++) {
        pcntl_signal_dispatch();
        usleep(10000);
    }
    exit($handled ? 0 : 3);
}
pcntl_waitpid($pid, $status);
var_dump(pcntl_wifexited($status) && pcntl_wexitstatus($status) === 0
    || pcntl_wifsignaled($status) && pcntl_wtermsig($status) === SIGSEGV);
?>
--EXPECT--
bool(true)
