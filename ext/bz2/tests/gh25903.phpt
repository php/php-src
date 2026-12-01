--TEST--
GH-25903 (bzip2.decompress write filter writes past its input buffer after a data error)
--EXTENSIONS--
bz2
--ENV--
USE_ZEND_ALLOC=0
--FILE--
<?php
$fp = fopen('php://memory', 'w+');
stream_filter_append($fp, 'bzip2.decompress', STREAM_FILTER_WRITE);
$failed = 0;
for ($i = 0; $i < 2100; $i++) {
    if (@fwrite($fp, 'B') === false) {
        $failed++;
    }
}
var_dump($failed);
fclose($fp);
?>
--EXPECT--
int(2099)
