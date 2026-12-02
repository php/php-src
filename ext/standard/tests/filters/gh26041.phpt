--TEST--
GH-26041 (convert.quoted-printable-encode splits UTF-8 characters across lines)
--FILE--
<?php
function encode(string $input, int $width, bool $binary = false): void {
    $options = ['line-length' => $width, 'line-break-chars' => "\r\n", 'binary' => $binary];

    $read = fopen('php://memory', 'w+');
    fwrite($read, $input);
    rewind($read);
    stream_filter_append($read, 'convert.quoted-printable-encode', STREAM_FILTER_READ, $options);
    $encoded = stream_get_contents($read);
    echo $encoded, "\n";

    $write = fopen('php://memory', 'w+');
    stream_filter_append($write, 'convert.quoted-printable-encode', STREAM_FILTER_WRITE, $options);
    foreach (str_split($input) as $byte) {
        fwrite($write, $byte);
    }
    rewind($write);
    if (stream_get_contents($write) !== $encoded) {
        echo "Write filter produced different output\n";
    }
}

foreach ([[7, "\u{00A0}"], [4, "\u{20AC}"], [1, "\u{1F600}"]] as [$prefix, $char]) {
    $exactFit = str_repeat('A', $prefix) . $char;
    encode($exactFit . "\r\nA" . $exactFit, 14);
}
encode("A\u{1F600}", 7);
encode("AAAAAAAA\u{00A0}", 14, binary: true);
?>
--EXPECT--
AAAAAAA=C2=A0
AAAAAAAA=
=C2=A0
AAAA=E2=82=AC
AAAAA=
=E2=82=AC
A=F0=9F=98=80
AA=
=F0=9F=98=80
A=F0=
=9F=98=
=80
AAAAAAAA=C2=
=A0
