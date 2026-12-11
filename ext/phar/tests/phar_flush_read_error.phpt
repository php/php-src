--TEST--
Phar: a failed read while rewriting an archive throws instead of writing truncated data
--EXTENSIONS--
phar
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') {
    die('skip truncates an open archive');
}
?>
--INI--
phar.readonly=0
--FILE--
<?php
foreach (['phar', 'zip'] as $ext) {
    $file = __DIR__ . "/phar_flush_read_error.$ext";
    $archive = $ext === 'phar' ? new Phar("$file.tmp.phar") : new PharData("$file.tmp.zip");
    $archive->addFromString('data.txt', str_repeat('0123456789', 10000));
    copy("$file.tmp.$ext", $file);

    $archive = $ext === 'phar' ? new Phar($file) : new PharData($file);
    $fp = fopen($file, 'r+');
    ftruncate($fp, 20000);
    fclose($fp);
    try {
        $archive['data.txt']->setMetadata('x');
        echo "not reached\n";
    } catch (PharException $e) {
        echo $e::class, ': ', str_replace(__DIR__ . '/', '', $e->getMessage()), PHP_EOL;
    }
}
?>
--CLEAN--
<?php
foreach (['phar', 'zip'] as $ext) {
    @unlink(__DIR__ . "/phar_flush_read_error.$ext");
    @unlink(__DIR__ . "/phar_flush_read_error.$ext.tmp.$ext");
}
?>
--EXPECT--
PharException: unable to read file "data.txt" while creating new phar "phar_flush_read_error.phar"
PharException: phar zip flush of "phar_flush_read_error.zip" failed: unable to read file "data.txt" to zip-based phar "phar_flush_read_error.zip"
