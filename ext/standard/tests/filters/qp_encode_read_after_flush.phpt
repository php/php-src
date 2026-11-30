--TEST--
convert.quoted-printable-encode read filter resets a flushed partial line break
--FILE--
<?php
$fp = fopen('php://temp', 'w+');
fwrite($fp, "a\r");
rewind($fp);
stream_filter_append($fp, 'convert.quoted-printable-encode', STREAM_FILTER_READ, [
    'line-break-chars' => "\r\n",
    'line-length' => 76,
]);
$encoded = stream_get_contents($fp);
var_dump($encoded);

fseek($fp, 0, SEEK_END);
fwrite($fp, "\nbcd");
fseek($fp, 2);
$encoded .= stream_get_contents($fp);
var_dump($encoded, quoted_printable_decode($encoded) === "a\r\nbcd");
?>
--EXPECT--
string(4) "a=0D"
string(10) "a=0D=0Abcd"
bool(true)
