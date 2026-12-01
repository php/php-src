--TEST--
GH-25956 quoted-printable encode preserves trailing whitespace with a partial line break
--FILE--
<?php
function encodeRead(string $input, string $lineBreak): string {
    $stream = fopen('php://temp', 'w+');
    fwrite($stream, $input);
    rewind($stream);
    stream_filter_append($stream, 'convert.quoted-printable-encode', STREAM_FILTER_READ, [
        'line-break-chars' => $lineBreak,
        'line-length' => 76,
    ]);
    $encoded = stream_get_contents($stream);
    fclose($stream);
    return bin2hex($encoded);
}

function encodeWrite(string $input, string $lineBreak): string {
    $stream = fopen('php://temp', 'w+');
    $filter = stream_filter_append($stream, 'convert.quoted-printable-encode', STREAM_FILTER_WRITE, [
        'line-break-chars' => $lineBreak,
        'line-length' => 76,
    ]);
    fwrite($stream, $input);
    stream_filter_remove($filter);
    rewind($stream);
    $encoded = stream_get_contents($stream);
    fclose($stream);
    return bin2hex($encoded);
}

echo "read trailing space: ", encodeRead("abc ", " X"), "\n";
echo "read trailing tab: ", encodeRead("abc\t", "\tX"), "\n";
echo "read two pending spaces: ", encodeRead("abc  ", "  X"), "\n";
echo "read complete line break: ", encodeRead("abc Xdef", " X"), "\n";
echo "write trailing space: ", encodeWrite("abc ", " X"), "\n";
?>
--EXPECT--
read trailing space: 6162633d3230
read trailing tab: 6162633d3039
read two pending spaces: 6162633d32303d3230
read complete line break: 6162632058646566
write trailing space: 6162633d3230
