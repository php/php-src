--TEST--
iptcembed() copies the second of APP0 and APP1 without looking for markers in it
--FILE--
<?php
$file = __DIR__ . '/iptcembed_app0_app1.jpg';

function segment(int $marker, string $data): string {
    return "\xFF" . chr($marker) . pack('n', strlen($data) + 2) . $data;
}

$app0 = segment(0xE0, "JFIF\0\x01\x01\0\0\x01\0\x01\0\0");
$image = segment(0xC0, "\x08\0\x01\0\x01\x01\x01\x11\0")
    . segment(0xDA, "\x01\x01\0\0\x3F\0") . "\0\xFF\xD9";
$oldIptc = segment(0xED, "Photoshop 3.0\0008BIM\x04\x04\0\0\0\0\0\x08\x1C\x02\x78\0\x03old");
$iptc = "\x1C\x02\x78\0\x03new";

$payloads = [
    'no marker'   => 'plain',
    'EOI marker'  => "\xFF\xD9",
    'APP13 marker' => "\xFF\xED\0\x04ab",
    'SOS marker'  => "\xFF\xDA",
];
foreach ($payloads as $name => $payload) {
    $app1 = segment(0xE1, "Exif\0\0" . $payload . 'end of APP1');
    file_put_contents($file, "\xFF\xD8" . $app0 . $app1 . $oldIptc . $image);
    $result = iptcembed($iptc, $file);

    echo $name, "\n";
    var_dump(str_contains($result, $app1), str_ends_with($result, $image));
    var_dump(substr_count($result, 'Photoshop 3.0'));
    file_put_contents($file, $result);
    getimagesize($file, $info);
    var_dump(iptcparse($info['APP13'])['2#120'][0]);
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/iptcembed_app0_app1.jpg');
?>
--EXPECT--
no marker
bool(true)
bool(true)
int(1)
string(3) "new"
EOI marker
bool(true)
bool(true)
int(1)
string(3) "new"
APP13 marker
bool(true)
bool(true)
int(1)
string(3) "new"
SOS marker
bool(true)
bool(true)
int(1)
string(3) "new"
