# The SSL library (ssl.lib, Breadbox): SSLeay 0.9.0b (SSL 2/3, TLS 1.0 client,
# RC4/MD5/SHA-1, RSA) in C, the software build of the 16-bit sources (without
# COMPILE_OPTION_HOST_SERVICE: no host service).  ssl32.gp has the exports (C
# names; -UMSDOS: DJGPP defines it, the sources take it for the Microsoft world; GEOS_MEM off: the s2 packet buffers come from malloc); the 16-bit build keeps ssl.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_s ${CMAKE_CURRENT_SOURCE_DIR})
set(_ssl_src)
foreach(f
    asn1/a_bitstr asn1/a_bmp asn1/a_bool asn1/a_bytes asn1/a_d2i_fp
    asn1/a_digest asn1/a_dup asn1/a_hdr asn1/a_i2d_fp asn1/a_int asn1/a_meth
    asn1/a_object asn1/a_octet asn1/a_print asn1/a_set asn1/asn1_lib
    asn1/a_type asn1/a_utctm asn1/a_verify asn1/d2i_pr asn1/d2i_pu
    asn1/d2i_r_pr asn1/d2i_r_pu asn1/evp_asn1 asn1/i2d_pr asn1/i2d_pu
    asn1/i2d_r_pr asn1/i2d_r_pu asn1/x_algor asn1/x_attrib asn1/x_cinf
    asn1/x_crl asn1/x_exten asn1/x_info asn1/x_name asn1/x_pkey
    asn1/x_pubkey asn1/x_req asn1/x_sig asn1/x_spki asn1/x_val asn1/x_x509
    bio/bf_buff bio/bio_lib bio/bss_sock
    bn/bn_add bn/bn_blind bn/bn_div bn/bn_exp bn/bn_gcd bn/bn_lib bn/bn_m
    bn/bn_mod bn/bn_mont bn/bn_mpi bn/bn_mul bn/bn_mulw bn/bn_rand
    bn/bn_recp bn/bn_shift bn/bn_sqr bn/bn_sub bn/bn_word
    buffer/buffer crypto/cryptlib crypto/ex_data err/err
    evp/digest evp/e_null evp/e_rc4 evp/evp_enc evp/m_md5 evp/m_sha1
    evp/names evp/p_lib evp/p_sign evp/p_verify hmac/hmac lhash/lhash
    md5/md5_dgst md5/md5_one objects/obj_dat objects/obj_lib rand/md_rand
    rc4/rc4_enc rc4/rc4_skey
    rsa/rsa_eay rsa/rsa_lib rsa/rsa_none rsa/rsa_pk1 rsa/rsa_sign rsa/rsa_ssl
    sha/sha1dgst
    ssl/s23_clnt ssl/s23_lib ssl/s23_meth ssl/s23_pkt ssl/s2_clnt ssl/s2_enc
    ssl/s2_lib ssl/s2_meth ssl/s2_pkt ssl/s3_both ssl/s3_clnt ssl/s3_enc
    ssl/s3_lib ssl/s3_meth ssl/s3_pkt ssl/ssl_algs ssl/ssl_asn1 ssl/ssl_cert
    ssl/ssl_ciph ssl/ssl_lib ssl/ssl_rsa ssl/ssl_sess ssl/t1_clnt ssl/t1_enc
    ssl/t1_lib ssl/t1_meth stack/stack
    x509/x509_cmp x509/x509_ext x509/x509_lu x509/x509_obj x509/x509type
    x509/x509_v3 x509/x509_vfy x509/x_all)
  list(APPEND _ssl_src ${_s}/${f}.c)
endforeach()
set_source_files_properties(${_ssl_src}
  PROPERTIES COMPILE_OPTIONS "-w;-std=gnu89;-UMSDOS")
geos_geode(ssl TREE SYSTEM ${_ssl_src}
           GP ssl32.gp REV ${_s}/ssl.rev
           INCLUDES ${_s} ${_s}/asn1 ${_s}/bio ${_s}/bn ${_s}/buffer
                    ${_s}/crypto ${_s}/err ${_s}/evp ${_s}/hmac ${_s}/lhash
                    ${_s}/md5 ${_s}/objects ${_s}/rand ${_s}/rc4 ${_s}/rsa
                    ${_s}/sha ${_s}/ssl ${_s}/stack ${_s}/x509
           DEFINITIONS __GEOS__ L_ENDIAN NO_ERR NO_STDIO NO_BLOWFISH NO_BF
                       NO_IDEA NO_RC2 NO_MD2 NO_CAST NO_RC5 NO_MDC2 NO_DH
                       NO_SHA NO_DES NO_DSA NO_RIPEMD GEOS_CLIENT
                       GEOS_ERROR)
