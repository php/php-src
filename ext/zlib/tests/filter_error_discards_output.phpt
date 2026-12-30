--TEST--
Output that zlib.inflate appended before a data error is discarded on write and flush
--EXTENSIONS--
zlib
--FILE--
<?php
// One stored block larger than the 32 KB input buffer, then an invalid block type.
$corrupt = "\x00" . pack('vv', 60000, 60000 ^ 0xffff) . str_repeat('a', 60000) . "\xff";

$fp = fopen('php://memory', 'w+');
stream_filter_append($fp, 'zlib.inflate', STREAM_FILTER_WRITE);
var_dump(fwrite($fp, $corrupt));
fclose($fp);

$fp = fopen('php://memory', 'w+');
$deflate = stream_filter_append($fp, 'zlib.deflate', STREAM_FILTER_WRITE, 1);
stream_filter_append($fp, 'zlib.inflate', STREAM_FILTER_WRITE);
stream_filter_append($fp, 'zlib.inflate', STREAM_FILTER_WRITE);
var_dump(fwrite($fp, $corrupt));
var_dump(stream_filter_remove($deflate));
fclose($fp);
?>
--EXPECTF--
Notice: fwrite(): zlib: data error in %s on line %d
bool(false)
int(60006)

Notice: stream_filter_remove(): zlib: data error in %s on line %d

Warning: stream_filter_remove(): Unable to flush filter, not removing in %s on line %d
bool(false)
