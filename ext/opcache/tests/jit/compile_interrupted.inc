<?php

function compile_interrupted_load(string $file): void
{
    $code = <<<'PHP'
    <?php
    function helper(int $n): int {
        return $n + 1;
    }
    function big(int $mode, int $n): int {
        if ($mode === 1) {
            while (true);
        }
        if ($mode === 2) {
            for ($i = 0; ; $i++) {
                if ($i === 3) {
                    ini_set('opcache.jit_debug', 2);
                }
            }
        }
        if ($n > 1) {
    PHP;
    $code .= str_repeat("        \$n = (\$n ^ 7) + 1;\n", 2000);
    $code .= <<<'PHP'
        }
        return helper($n);
    }
    function caller(int $n): int {
        return big(0, $n) + helper($n);
    }
    PHP;
    file_put_contents($file, $code);
    require $file;
}

/* Kills a forked child with $signal while it is blocked writing the JIT SSA dump in the middle of a compile. */
function compile_interrupted(callable $child, callable $parent, int $signal): void
{
    if (($_SERVER['argv'][1] ?? '') === 'inner') {
        $pid = pcntl_fork();
        if ($pid === 0) {
            $child();
            exit(0);
        }
        echo $pid, "\n";
        pcntl_waitpid($pid, $status);
        echo pcntl_wifsignaled($status) ? pcntl_wtermsig($status) : -1, "\n";
        var_dump($parent());
        /* Each call reruns the whole script, so the inner process must not reach the next call. */
        exit(0);
    }

    /* fclose(STDERR) would close libc's stderr too, so the script reruns with stderr on a pipe the child inherits. */
    $cmd = escapeshellarg(PHP_BINARY) . ' ' . getenv('TEST_PHP_EXTRA_ARGS') . ' '
        . escapeshellarg($_SERVER['SCRIPT_FILENAME']) . ' inner';
    $proc = proc_open($cmd, [1 => ['pipe', 'w'], 2 => ['pipe', 'w']], $pipes);
    $pid = (int) fgets($pipes[1]);
    var_dump(fread($pipes[2], 1) !== '');
    if ($pid > 0) {
        posix_kill($pid, $signal);
    }
    /* The child may defer SIGTERM until the compile ends, so let it finish writing. */
    stream_get_contents($pipes[2]);
    var_dump((int) fgets($pipes[1]) === $signal);
    echo stream_get_contents($pipes[1]);
    $status = proc_close($proc);
    if ($status !== 0) {
        echo "Inner process exited with status $status\n";
    }
}
