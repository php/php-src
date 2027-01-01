--TEST--
exif_thumbnail() writes FLOAT and DOUBLE values in the byte order of the file
--EXTENSIONS--
exif
--FILE--
<?php
/* A TIFF whose IFD1 describes an uncompressed thumbnail, plus the given extra tags. */
function tiff_with_thumbnail(string $order, array $extra): string
{
    [$s, $l] = $order === 'II' ? ['v', 'V'] : ['n', 'N'];
    $entry = fn($tag, $format, $count, $value) => pack("$s$s$l", $tag, $format, $count) . str_pad($value, 4, "\0");
    $ifd1 = 8 + 2 + 12 + 4;
    $n = 5 + count($extra);
    $data = $ifd1 + 2 + $n * 12 + 4;
    $out = $order . pack("$s$l", 42, 8) . pack($s, 1) . $entry(0x112, 3, 1, pack($s, 1)) . pack($l, $ifd1);
    $out .= pack($s, $n) . $entry(0x100, 3, 1, pack($s, 1)) . $entry(0x101, 3, 1, pack($s, 1))
        . $entry(0x103, 3, 1, pack($s, 1)) . $entry(0x111, 4, 1, pack($l, $data)) . $entry(0x117, 4, 1, pack($l, 4));
    $tail = "DATA";
    foreach ($extra as [$tag, $format, $count, $value]) {
        if (strlen($value) > 4) {
            $offset = pack($l, $data + strlen($tail));
            $tail .= $value;
            $value = $offset;
        }
        $out .= $entry($tag, $format, $count, $value);
    }
    return $out . pack($l, 0) . $tail;
}

$file = __DIR__ . '/exif_thumbnail_float_byte_order.tiff';
foreach (['II' => ['g', 'e', 'v', 'V'], 'MM' => ['G', 'E', 'n', 'N']] as $order => [$float, $double, $s, $l]) {
    file_put_contents($file, tiff_with_thumbnail($order, [
        [0xFD00, 11, 1, pack($float, 1.5)],
        [0xFD01, 11, 2, pack("{$float}2", 1.5, -2.25)],
        [0xFD02, 12, 1, pack($double, 1.1)],
    ]));
    $thumb = exif_thumbnail($file);
    foreach ([0xFD00 => 4, 0xFD01 => 8, 0xFD02 => 8] as $tag => $size) {
        $value = substr($thumb, strpos($thumb, pack($s, $tag)) + 8, 4);
        if ($size > 4) {
            $value = substr($thumb, unpack($l, $value)[1], $size);
        }
        echo $order, ' ', dechex($tag), ' ', implode(' ', unpack(($size === 8 && $tag === 0xFD02 ? $double : $float) . '*', $value)), "\n";
    }
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/exif_thumbnail_float_byte_order.tiff');
?>
--EXPECT--
II fd00 1.5
II fd01 1.5 -2.25
II fd02 1.1
MM fd00 1.5
MM fd01 1.5 -2.25
MM fd02 1.1
