--TEST--
convert.quoted-printable-decode: whitespace between "=" and an auto-detected line break
--FILE--
<?php
function decode(array $chunks, array $options = []): string {
    $fp = fopen('php://memory', 'w+');
    $filter = stream_filter_append($fp, 'convert.quoted-printable-decode', STREAM_FILTER_WRITE, $options);
    foreach ($chunks as $chunk) {
        fwrite($fp, $chunk);
    }
    stream_filter_remove($filter);
    rewind($fp);
    return stream_get_contents($fp);
}

foreach ([" \r\n", "\t\r\n", " \t \r\n", " \n", " \r"] as $break) {
    $input = "a=" . $break . "b";
    echo json_encode($input), "\n";
    var_dump(decode([$input]));
    var_dump(decode(str_split($input)));
}

echo "With line-break-chars\n";
var_dump(decode(["a= \r\nb"], ['line-break-chars' => "\r\n"]));

echo "Not a line break\n";
var_dump(decode(["a= 41"]));
?>
--EXPECTF--
"a= \r\nb"
string(2) "ab"
string(2) "ab"
"a=\t\r\nb"
string(2) "ab"
string(2) "ab"
"a= \t \r\nb"
string(2) "ab"
string(2) "ab"
"a= \nb"
string(2) "ab"
string(2) "ab"
"a= \rb"
string(2) "ab"
string(2) "ab"
With line-break-chars
string(2) "ab"
Not a line break

Warning: fwrite(): Stream filter (convert.quoted-printable-decode): invalid byte sequence in %s on line %d
string(0) ""
