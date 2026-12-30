--TEST--
GHSA-626f-5vcj-8h2p: uploaded files are removed when the request startup runs out of memory
--SKIPIF--
<?php require __DIR__ . "/oom_rfc1867_skipif.inc"; ?>
--FILE--
<?php
require __DIR__ . '/oom_rfc1867.inc';

$dir = sys_get_temp_dir() . '/GHSA-626f-5vcj-8h2p';
@mkdir($dir);

oom_rfc1867_request(function ($fh) {
    oom_rfc1867_part($fh,
        "Content-Disposition: form-data; name=\"file\"; filename=\"file.txt\"\r\nContent-Type: text/plain",
        'x');
    fwrite($fh, '--' . OOM_RFC1867_BOUNDARY . "\r\n"
        . "Content-Disposition: form-data; name=\"f\"\r\n\r\n");
    oom_rfc1867_fill($fh, 6 * 1024 * 1024, 'x');
    fwrite($fh, "\r\n");
}, '8M', ['upload_tmp_dir=' . $dir]);

var_dump(glob($dir . '/*'));
?>
--CLEAN--
<?php
$dir = sys_get_temp_dir() . '/GHSA-626f-5vcj-8h2p';
foreach (glob($dir . '/*') as $file) {
    unlink($file);
}
@rmdir($dir);
?>
--EXPECTF--
Fatal error: Allowed memory size of 8388608 bytes exhausted %S(tried to allocate %d bytes) in Unknown on line 0
array(0) {
}
