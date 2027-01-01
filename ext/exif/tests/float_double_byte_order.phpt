--TEST--
exif_read_data(): FLOAT and DOUBLE values follow the byte order of the file
--EXTENSIONS--
exif
--FILE--
<?php
$file = __DIR__ . '/float_double_byte_order.tiff';

foreach (['II' => ['v', 'V', 'g', 'e'], 'MM' => ['n', 'N', 'G', 'E']] as $order => [$short, $long, $float, $double]) {
    $entry = fn($tag, $format, $count, $value) => pack($short . $short . $long, $tag, $format, $count) . $value;

    /* Header, four entries and the next IFD offset take 62 bytes. */
    $tiff = $order . pack($short . $long, 42, 8) . pack($short, 4)
        . $entry(0xFD00, 11, 1, pack($float, 1.5))
        . $entry(0xFD01, 11, 2, pack($long, 62))
        . $entry(0xFD02, 12, 1, pack($long, 70))
        . $entry(0xFD03, 12, 2, pack($long, 78))
        . pack($long, 0)
        . pack($float . '2', 0.25, -2.5)
        . pack($double, 1234.5)
        . pack($double . '2', 0.125, -1e100);
    file_put_contents($file, $tiff);

    $data = exif_read_data($file);
    echo $order, "\n";
    foreach (['0xFD00', '0xFD01', '0xFD02', '0xFD03'] as $tag) {
        echo $tag, ': ', json_encode($data["UndefinedTag:$tag"]), "\n";
    }
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/float_double_byte_order.tiff');
?>
--EXPECT--
II
0xFD00: 1.5
0xFD01: [0.25,-2.5]
0xFD02: 1234.5
0xFD03: [0.125,-1.0e+100]
MM
0xFD00: 1.5
0xFD01: [0.25,-2.5]
0xFD02: 1234.5
0xFD03: [0.125,-1.0e+100]
