--TEST--
JIT: func_info left by a killed hot counter compile is not reused
--EXTENSIONS--
opcache
pcntl
posix
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=1235
opcache.jit_buffer_size=16M
opcache.jit_hot_func=1
--SKIPIF--
<?php
if (!(opcache_get_status()['jit']['on'] ?? false)) die('skip JIT is not available');
?>
--FILE--
<?php
require __DIR__ . '/compile_interrupted.inc';
compile_interrupted_load(__DIR__ . '/compile_interrupted_hot_counters.gen.inc');
foreach ([SIGTERM, SIGKILL] as $signal) {
    compile_interrupted(
        function () {
            ini_set('opcache.jit_debug', 2);
            big(0, 1);
        },
        function () {
            return caller(1);
        },
        $signal,
    );
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/compile_interrupted_hot_counters.gen.inc');
?>
--EXPECT--
bool(true)
bool(true)
int(4)
bool(true)
bool(true)
int(4)
