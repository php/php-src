--TEST--
curl_copy_handle() returns false when the handle can not be cloned
--EXTENSIONS--
curl
--INI--
open_basedir={PWD}
--FILE--
<?php

function test(CurlHandle $ch): void {
    echo "curl_copy_handle():\n";
    var_dump(curl_copy_handle($ch));

    echo "clone:\n";
    try {
        var_dump(clone $ch);
    } catch (Throwable $e) {
        do {
            echo $e::class, ": ", $e->getMessage(), "\n";
        } while ($e = $e->getPrevious());
    }
}

/* The handle keeps the post fields, and the mime structure of the copy is
 * built from them again. Change the files after curl_setopt(), so that it
 * fails for the copy. */

echo "# Exception while building the mime structure\n";
$file = new CURLStringFile('data', 'file.txt');
$ch = curl_init();
var_dump(curl_setopt($ch, CURLOPT_POSTFIELDS, ['file' => $file]));
unset($file->data);
test($ch);

echo "# The handle can be copied again once the file is valid\n";
$file->data = 'data';
var_dump(curl_copy_handle($ch) instanceof CurlHandle);

echo "# Error while building the mime structure\n";
$file = new CURLFile(__FILE__);
$ch = curl_init();
var_dump(curl_setopt($ch, CURLOPT_POSTFIELDS, ['file' => $file]));
$file->name = dirname(__DIR__) . '/curl.stub.php';
test($ch);

?>
--EXPECTF--
# Exception while building the mime structure
bool(true)
curl_copy_handle():

Warning: curl_copy_handle(): Cannot duplicate cURL handle in %s on line %d
bool(false)
clone:
Exception: Failed to clone CurlHandle
Error: Typed property CURLStringFile::$data must not be accessed before initialization
# The handle can be copied again once the file is valid
bool(true)
# Error while building the mime structure
bool(true)
curl_copy_handle():

Warning: curl_copy_handle(): open_basedir restriction in effect. File(%scurl.stub.php) is not within the allowed path(s): (%s) in %s on line %d

Warning: curl_copy_handle(): Cannot duplicate cURL handle in %s on line %d
bool(false)
clone:

Warning: test(): open_basedir restriction in effect. File(%scurl.stub.php) is not within the allowed path(s): (%s) in %s on line %d
Exception: Failed to clone CurlHandle
