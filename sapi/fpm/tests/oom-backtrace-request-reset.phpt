--TEST--
FPM: OOM backtrace is available during shutdown and reset before the next request
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php
require_once "tester.inc";

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
env[ZEND_ASAN_FORCE_FAST_SHUTDOWN] = 1
EOT;

$code = <<<'PHP'
<?php
echo getmypid(), "\n";
if (isset($_GET['oom'])) {
    register_shutdown_function(function () {
        $error = error_get_last();
        echo isset($error['trace'])
            && array_column($error['trace'], 'function') === ['str_repeat', 'trigger_oom']
            ? 'trace' : 'missing';
    });
    function trigger_oom() {
        $data = [];
        while (true) {
            $data[] = str_repeat('x', 1024 * 1024);
        }
    }
    trigger_oom();
}
echo date_default_timezone_get(), "\n";
PHP;

$tester = new FPM\Tester($cfg, $code);
$tester->start(iniEntries: [
    'memory_limit' => '16M',
    'fatal_error_backtraces' => '1',
    'zend.exception_ignore_args' => '1',
    'display_errors' => '0',
    'log_errors' => '1',
    'date.timezone' => 'UTC',
]);
$tester->expectLogStartNotices();
$response = $tester->request('oom=1')->expectErrorPattern(
    '/\APHP message: PHP Fatal error:  Allowed memory size of [^\n]*\n'
        . 'Stack trace:\n#0 [^\n]*: str_repeat\(\)\n'
        . '#1 [^\n]*: trigger_oom\(\)\n#2 \{main\}\z/'
);
[$pid, $trace] = explode("\n", $response->getBody(), 2);
var_dump(preg_match('/^\d+$/D', $pid) === 1);
var_dump($trace === 'trace');

$tester->request(headers: ['PHP_VALUE' => 'date.timezone=invalid'])
    ->expectBody($pid . "\nUTC")
    ->expectError("PHP message: PHP Warning:  PHP Request Shutdown: "
        . "Invalid date.timezone value 'invalid', using 'UTC' instead in Unknown on line 0");
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();
?>
Done
--EXPECT--
bool(true)
bool(true)
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
