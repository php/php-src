--TEST--
FPM: Requests start in the worker's current directory
--SKIPIF--
<?php
include "skipif.inc";
if (!is_link('/proc/thread-self/cwd')) die('skip requires Linux procfs');
?>
--FILE--
<?php
require_once "tester.inc";

chdir(__DIR__);
$poolDir = dirname(__DIR__);
$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
chdir = $poolDir
EOT;

$code = <<<'PHP'
<?php
register_shutdown_function(function () {
    // PHP restores the pre-script directory before shutdown callbacks run.
    if (isset($_GET['move'])) {
        chdir(__DIR__);
        echo readlink('/proc/thread-self/cwd');
    } else {
        echo getcwd(), "\n", readlink('/proc/thread-self/cwd');
    }
});
PHP;

$tester = new FPM\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
$expected = "$poolDir\n$poolDir";
$relativeScript = basename(__DIR__) . '/' . basename($tester->makeSourceFile());
$tester->request(scriptFilename: $relativeScript)->expectBody($expected);
$workerDir = $tester->request('move=1')->getBody();
// A native chdir persists in the worker. An emulated chdir only affects this request.
$nextScript = $workerDir === __DIR__ ? basename($relativeScript) : $relativeScript;
$tester->request(scriptFilename: $nextScript)->expectBody("$workerDir\n$workerDir");
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();
?>
Done
--EXPECT--
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
