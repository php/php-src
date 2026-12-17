--TEST--
GHSA-626f-5vcj-8h2p: uploaded and temporary files are removed on a hard memory limit, moved ones are kept
--SKIPIF--
<?php require __DIR__ . "/oom_rfc1867_skipif.inc"; ?>
--FILE--
<?php
require __DIR__ . '/oom_rfc1867.inc';

$dir = sys_get_temp_dir() . '/GHSA-626f-5vcj-8h2p_hard_memory_limit';
@mkdir($dir);

oom_rfc1867_request(function ($fh) {
    foreach (['moved', 'removed'] as $name) {
        oom_rfc1867_part($fh,
            "Content-Disposition: form-data; name=\"$name\"; filename=\"$name.txt\"\r\nContent-Type: text/plain",
            'x');
    }
}, '8M', [
    'upload_tmp_dir=' . $dir,
    'sys_temp_dir=' . $dir,
], __DIR__ . '/GHSA-626f-5vcj-8h2p_hard_memory_limit.inc');

var_dump(glob($dir . '/*'));
?>
--CLEAN--
<?php
$dir = sys_get_temp_dir() . '/GHSA-626f-5vcj-8h2p_hard_memory_limit';
foreach (glob($dir . '/*') as $file) {
    unlink($file);
}
@rmdir($dir);
?>
--EXPECTF--
stderr: 3 files before the hard memory limit
Hard memory limit of 16777216 bytes exhausted %S(tried to allocate %d bytes) in %s on line %d
array(1) {
  [0]=>
  string(%d) "%s/moved"
}
