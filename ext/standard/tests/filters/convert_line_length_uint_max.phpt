--TEST--
convert filters reject line-length values above UINT_MAX
--SKIPIF--
<?php
if (PHP_INT_SIZE < 8) {
    die('skip requires a 64-bit platform');
}
?>
--FILE--
<?php
$filters = [
    'convert.base64-encode',
    'convert.quoted-printable-encode',
];

foreach ($filters as $filter) {
    foreach ([2 ** 32, 2 ** 32 + 76] as $lineLength) {
        $stream = tmpfile();
        fwrite($stream, 'A');
        rewind($stream);

        try {
            stream_filter_append($stream, $filter, STREAM_FILTER_READ, [
                'line-length' => $lineLength,
            ]);
        } catch (ValueError $error) {
            echo $filter, ': ', $error->getMessage(), "\n";
        }

        var_dump(stream_get_contents($stream));
        fclose($stream);
    }
}
?>
--EXPECT--
convert.base64-encode: line-length 4294967296 is outside the uint32_t range
string(1) "A"
convert.base64-encode: line-length 4294967372 is outside the uint32_t range
string(1) "A"
convert.quoted-printable-encode: line-length 4294967296 is outside the uint32_t range
string(1) "A"
convert.quoted-printable-encode: line-length 4294967372 is outside the uint32_t range
string(1) "A"
