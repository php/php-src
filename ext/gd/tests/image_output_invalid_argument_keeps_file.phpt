--TEST--
A rejected quality or speed argument does not truncate the target file
--EXTENSIONS--
gd
--FILE--
<?php
$im = imagecreatetruecolor(4, 4);
$file = __DIR__ . '/image_output_invalid_argument_keeps_file.out';

$calls = ['imagepng quality' => fn() => imagepng($im, $file, 10)];
if (function_exists('imagewebp')) {
    $calls['imagewebp quality'] = fn() => imagewebp($im, $file, -2);
}
if (function_exists('imageavif')) {
    $calls['imageavif quality'] = fn() => imageavif($im, $file, 101);
    $calls['imageavif speed'] = fn() => imageavif($im, $file, 50, 11);
}
if (function_exists('imagejpeg')) {
    $calls['imagejpeg quality'] = fn() => imagejpeg($im, $file, 101);
}

foreach ($calls as $name => $call) {
    file_put_contents($file, 'original');
    try {
        $call();
        echo "$name: no exception\n";
    } catch (ValueError) {
        if (file_get_contents($file) !== 'original') {
            echo "$name: target file truncated\n";
        }
    }
}
echo "Done\n";
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/image_output_invalid_argument_keeps_file.out');
?>
--EXPECT--
Done
