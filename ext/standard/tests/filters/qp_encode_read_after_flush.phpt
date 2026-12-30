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

class AppendOnClose extends php_user_filter {
    public function filter($in, $out, &$consumed, bool $closing): int {
        if ($closing) {
            stream_bucket_append($out, stream_bucket_new($this->stream, "\nbcd"));
        }
        return PSFS_PASS_ON;
    }
}
stream_filter_register('append-on-close', AppendOnClose::class);
$source = stream_filter_prepend($fp, 'append-on-close', STREAM_FILTER_READ);
stream_filter_remove($source);
$encoded .= stream_get_contents($fp);
var_dump($encoded, quoted_printable_decode($encoded) === "a\r\nbcd");
?>
--EXPECT--
string(4) "a=0D"
string(10) "a=0D=0Abcd"
bool(true)
