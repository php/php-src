--TEST--
GHSA-m3cg-vcm6-v2vc (pending double-byte lead byte hangs escapeshellarg() after a locale change)
--SKIPIF--
<?php
if (!setlocale(LC_CTYPE, 'zh_CN.GBK', 'zh_CN.gbk')) die('skip zh_CN.GBK locale not available');
if (!setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8')) die('skip C.UTF-8 locale not available');
?>
--FILE--
<?php
setlocale(LC_CTYPE, 'zh_CN.GBK', 'zh_CN.gbk');
var_dump(bin2hex(escapeshellarg("photo\x81")));
/* what RSHUTDOWN does after a script called setlocale() */
setlocale(LC_ALL, 'C');
setlocale(LC_CTYPE, 'C.UTF-8', 'C.utf8');
var_dump(escapeshellarg("hello"));
?>
--EXPECT--
string(14) "2770686f746f27"
string(7) "'hello'"
