--TEST--
JIT: func_info left by a killed root trace compile is not reused
--EXTENSIONS--
opcache
pcntl
posix
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=16M
opcache.jit_hot_loop=1
opcache.jit_hot_func=1
opcache.jit_hot_return=1
opcache.jit_hot_side_exit=1
--SKIPIF--
<?php
if (!(opcache_get_status()['jit']['on'] ?? false)) die('skip JIT is not available');
?>
--FILE--
<?php
require __DIR__ . '/compile_interrupted.inc';
compile_interrupted_load(__DIR__ . '/compile_interrupted_trace_root.gen.inc');
foreach ([SIGTERM, SIGKILL] as $signal) {
    compile_interrupted(
        function () {
            ini_set('opcache.jit_debug', 2);
            big(1, 0);
        },
        function () {
            $sum = 0;
            for ($i = 0; $i < 3; $i++) {
                $sum += big(0, 1);
            }
            return $sum;
        },
        $signal,
    );
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/compile_interrupted_trace_root.gen.inc');
?>
--EXPECT--
bool(true)
bool(true)
int(6)
bool(true)
bool(true)
int(6)
