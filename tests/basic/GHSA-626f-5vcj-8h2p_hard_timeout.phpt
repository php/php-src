--TEST--
GHSA-626f-5vcj-8h2p: uploaded and temporary files are removed on a hard timeout
--SKIPIF--
<?php
require __DIR__ . "/oom_rfc1867_skipif.inc";
if (getenv("SKIP_SLOW_TESTS")) die("skip slow test");
if (PHP_ZTS) die("skip hard_timeout works only on no-zts builds");
?>
--FILE--
<?php
require __DIR__ . '/oom_rfc1867.inc';

$dir = sys_get_temp_dir() . '/GHSA-626f-5vcj-8h2p_hard_timeout';
@mkdir($dir);

oom_rfc1867_request(function ($fh) {
    oom_rfc1867_part($fh,
        "Content-Disposition: form-data; name=\"file\"; filename=\"file.txt\"\r\nContent-Type: text/plain",
        'x');
}, '8M', [
    'upload_tmp_dir=' . $dir,
    'sys_temp_dir=' . $dir,
    'max_execution_time=1',
    'hard_timeout=1',
], __DIR__ . '/GHSA-626f-5vcj-8h2p_hard_timeout.inc');

var_dump(glob($dir . '/*'));
?>
--CLEAN--
<?php
$dir = sys_get_temp_dir() . '/GHSA-626f-5vcj-8h2p_hard_timeout';
foreach (glob($dir . '/*') as $file) {
    unlink($file);
}
@rmdir($dir);
?>
--EXPECTF--
stderr: 2 files before the hard timeout

Fatal error: Maximum execution time of 1+1 seconds exceeded (terminated) in %s on line %d
array(0) {
}
