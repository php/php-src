--TEST--
Closing a zip stream returns true on success
--EXTENSIONS--
zip
--FILE--
<?php
$file = __DIR__ . '/test_with_comment.zip';

$zip = new ZipArchive;
var_dump($zip->open($file));

echo "getStream(), read to the end\n";
$fp = $zip->getStream('foo');
var_dump(stream_get_contents($fp));
var_dump(fclose($fp));

echo "getStream(), partly read\n";
$fp = $zip->getStream('foo');
var_dump(fread($fp, 2));
var_dump(fclose($fp));

echo "getStreamIndex(), not read\n";
$fp = $zip->getStreamIndex(0);
var_dump(fclose($fp));

echo "getStream(), archive closed first\n";
$fp = $zip->getStream('foo');
var_dump($zip->close());
var_dump(fclose($fp));

echo "zip://\n";
$fp = fopen('zip://' . $file . '#foo', 'rb');
var_dump(stream_get_contents($fp));
var_dump(fclose($fp));
?>
--EXPECT--
bool(true)
getStream(), read to the end
string(5) "foo

"
bool(true)
getStream(), partly read
string(2) "fo"
bool(true)
getStreamIndex(), not read
bool(true)
getStream(), archive closed first
bool(true)
bool(true)
zip://
string(5) "foo

"
bool(true)
