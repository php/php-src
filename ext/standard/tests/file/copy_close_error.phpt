--TEST--
copy() fails when closing the destination stream fails
--EXTENSIONS--
zlib
--SKIPIF--
<?php
if (!file_exists('/dev/full')) die('skip needs /dev/full');
?>
--FILE--
<?php
// With empty input, gzip first writes to the destination during gzclose().
var_dump(copy('/dev/null', 'compress.zlib:///dev/null'));
var_dump(copy('/dev/null', 'compress.zlib:///dev/full'));
?>
--EXPECT--
bool(true)
bool(false)
