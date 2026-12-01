--TEST--
JIT: func_info left by a killed profiling compile is not reused
--EXTENSIONS--
opcache
pcntl
posix
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=1225
opcache.jit_buffer_size=16M
--SKIPIF--
<?php
if (!(opcache_get_status()['jit']['on'] ?? false)) die('skip JIT is not available');
?>
--FILE--
<?php
require __DIR__ . '/compile_interrupted.inc';
compile_interrupted_load(__DIR__ . '/compile_interrupted_prof_request.gen.inc');
foreach ([SIGTERM, SIGKILL] as $signal) {
    compile_interrupted(
        function () {
            for ($i = 0; $i < 10; $i++) {
                big(0, 1);
            }
            ini_set('opcache.jit_debug', 2);
        },
        function () {
            $sum = 0;
            for ($i = 0; $i < 10; $i++) {
                $sum += caller(1);
            }
            return $sum;
        },
        $signal,
    );
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/compile_interrupted_prof_request.gen.inc');
?>
--EXPECT--
bool(true)
bool(true)
int(40)
bool(true)
bool(true)
int(40)
