#
# The SSL library (ssl.lib) in C on Port32: SSLeay 0.9.0b, client side, the
# C names as exports (the 16-bit ssl.gp has the upper case Pascal names).
#
name ssl.lib
longname "SSL Library"
tokenchars "SSL "
tokenid 0

type library, single, c-api

entry SSLLIBRARYENTRY

library geos
library ansic
library socket

export SSLeay_add_ssl_algorithms
export SSLv2_client_method
export SSLv3_client_method
export SSLv23_client_method
export SSL_CTX_new
export SSL_CTX_free
export SSL_new
export SSL_free
export SSL_set_fd
export SSL_connect
export SSL_shutdown
export SSL_read
export SSL_write
export SSL_set_ssl_method
export SSL_get_ssl_method
export SSL_set_tlsext_host_name

# beyond the 16-bit ssl.gp: the crypto routines the tests of Port32 call
# (known answer tests, the TLS server of Port32/Tests/Geode/ssltest.goc)
export MD5
export MD5_Init
export MD5_Update
export MD5_Final
export SHA1_Init
export SHA1_Update
export SHA1_Final
export RC4_set_key
export RC4
export d2i_RSAPrivateKey
export RSA_private_encrypt
export RSA_public_decrypt
export RSA_private_decrypt
export RSA_public_encrypt
export RSA_free
export d2i_X509
export X509_free
export ERR_get_error_line
