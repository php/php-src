--TEST--
curl_copy_handle() does not discard exit() called while copying CURLOPT_POSTFIELDS
--EXTENSIONS--
curl
--FILE--
<?php

class ExitingFile extends CURLStringFile {
    public static bool $exit = false;

    public string $postname {
        get {
            if (self::$exit) {
                exit("Exit\n");
            }
            return $this->postname;
        }
    }
}

$ch = curl_init();
curl_setopt($ch, CURLOPT_POSTFIELDS, ['file' => new ExitingFile('data', 'file.txt')]);

ExitingFile::$exit = true;
var_dump(curl_copy_handle($ch));

echo "Not reached\n";

?>
--EXPECT--
Exit
