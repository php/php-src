--TEST--
openssl_pkey_export() SLH-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$config = ["config" => __DIR__ . "/openssl.cnf"];
$key = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S]);
$d = openssl_pkey_get_details($key);

echo "Export\n";
var_dump(openssl_pkey_export($key, $pem, null, $config));
var_dump(str_starts_with($pem, "-----BEGIN PRIVATE KEY-----"));
var_dump(openssl_pkey_get_details(openssl_pkey_get_private($pem)) == $d);

echo "Export with passphrase\n";
var_dump(openssl_pkey_export($key, $encPem, "secret", $config));
var_dump(str_starts_with($encPem, "-----BEGIN ENCRYPTED PRIVATE KEY-----"));
var_dump(@openssl_pkey_get_private($encPem, "wrong"));
var_dump(openssl_pkey_get_details(openssl_pkey_get_private($encPem, "secret")) == $d);

echo "Export to file\n";
$file = __DIR__ . "/openssl_pkey_export_slh_dsa.key";
var_dump(openssl_pkey_export_to_file($key, $file, null, $config));
var_dump(openssl_pkey_get_details(openssl_pkey_get_private("file://" . $file)) == $d);

echo "Export of key from file\n";
$fileKey = openssl_pkey_get_private("file://" . __DIR__ . "/private_slh_dsa_sha2_128s.key");
var_dump(openssl_pkey_export($fileKey, $filePem, null, $config));
var_dump(openssl_pkey_get_details(openssl_pkey_get_private($filePem))
    == openssl_pkey_get_details($fileKey));
?>
--CLEAN--
<?php
@unlink(__DIR__ . "/openssl_pkey_export_slh_dsa.key");
?>
--EXPECT--
Export
bool(true)
bool(true)
bool(true)
Export with passphrase
bool(true)
bool(true)
bool(false)
bool(true)
Export to file
bool(true)
bool(true)
Export of key from file
bool(true)
bool(true)
