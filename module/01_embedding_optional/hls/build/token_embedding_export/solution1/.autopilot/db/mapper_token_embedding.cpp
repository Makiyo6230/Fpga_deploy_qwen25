#include <systemc>
#include <vector>
#include <iostream>
#include "hls_stream.h"
#include "ap_int.h"
#include "ap_fixed.h"
using namespace std;
using namespace sc_dt;
class AESL_RUNTIME_BC {
  public:
    AESL_RUNTIME_BC(const char* name) {
      file_token.open( name);
      if (!file_token.good()) {
        cout << "Failed to open tv file " << name << endl;
        exit (1);
      }
      file_token >> mName;//[[[runtime]]]
    }
    ~AESL_RUNTIME_BC() {
      file_token.close();
    }
    int read_size () {
      int size = 0;
      file_token >> mName;//[[transaction]]
      file_token >> mName;//transaction number
      file_token >> mName;//pop_size
      size = atoi(mName.c_str());
      file_token >> mName;//[[/transaction]]
      return size;
    }
  public:
    fstream file_token;
    string mName;
};
struct __cosim_s2__ { char data[2]; };
struct __cosim_s4__ { char data[4]; };
extern "C" void token_embedding(int*, short*, int, int, int, int, int, int, volatile void *);
extern "C" void apatb_token_embedding_hw(volatile void * __xlx_apatb_param_input_ids, volatile void * __xlx_apatb_param_embedding_table, volatile void * __xlx_apatb_param_output, int __xlx_apatb_param_token_count, int __xlx_apatb_param_hidden_size, int __xlx_apatb_param_vocab_size, volatile void * __xlx_apatb_param_status) {
  // Collect __xlx_input_ids_output__tmp_vec
  vector<sc_bv<32> >__xlx_input_ids_output__tmp_vec;
  for (int j = 0, e = 36; j != e; ++j) {
    sc_bv<32> _xlx_tmp_sc;
    _xlx_tmp_sc.range(7, 0) = ((char*)__xlx_apatb_param_input_ids)[j*4+0];
    _xlx_tmp_sc.range(15, 8) = ((char*)__xlx_apatb_param_input_ids)[j*4+1];
    _xlx_tmp_sc.range(23, 16) = ((char*)__xlx_apatb_param_input_ids)[j*4+2];
    _xlx_tmp_sc.range(31, 24) = ((char*)__xlx_apatb_param_input_ids)[j*4+3];
    __xlx_input_ids_output__tmp_vec.push_back(_xlx_tmp_sc);
  }
  int __xlx_size_param_input_ids = 36;
  int __xlx_offset_param_input_ids = 0;
  int __xlx_offset_byte_param_input_ids = 0*4;
  for (int j = 0, e = 16128; j != e; ++j) {
    sc_bv<32> _xlx_tmp_sc;
    _xlx_tmp_sc.range(7, 0) = ((char*)__xlx_apatb_param_output)[j*4+0];
    _xlx_tmp_sc.range(15, 8) = ((char*)__xlx_apatb_param_output)[j*4+1];
    _xlx_tmp_sc.range(23, 16) = ((char*)__xlx_apatb_param_output)[j*4+2];
    _xlx_tmp_sc.range(31, 24) = ((char*)__xlx_apatb_param_output)[j*4+3];
    __xlx_input_ids_output__tmp_vec.push_back(_xlx_tmp_sc);
  }
  int __xlx_size_param_output = 16128;
  int __xlx_offset_param_output = 36;
  int __xlx_offset_byte_param_output = 36*4;
  int* __xlx_input_ids_output__input_buffer= new int[__xlx_input_ids_output__tmp_vec.size()];
  for (int i = 0; i < __xlx_input_ids_output__tmp_vec.size(); ++i) {
    __xlx_input_ids_output__input_buffer[i] = __xlx_input_ids_output__tmp_vec[i].range(31, 0).to_uint64();
  }
  // Collect __xlx_embedding_table__tmp_vec
  vector<sc_bv<16> >__xlx_embedding_table__tmp_vec;
  for (int j = 0, e = 136134656; j != e; ++j) {
    sc_bv<16> _xlx_tmp_sc;
    _xlx_tmp_sc.range(7, 0) = ((char*)__xlx_apatb_param_embedding_table)[j*2+0];
    _xlx_tmp_sc.range(15, 8) = ((char*)__xlx_apatb_param_embedding_table)[j*2+1];
    __xlx_embedding_table__tmp_vec.push_back(_xlx_tmp_sc);
  }
  int __xlx_size_param_embedding_table = 136134656;
  int __xlx_offset_param_embedding_table = 0;
  int __xlx_offset_byte_param_embedding_table = 0*2;
  short* __xlx_embedding_table__input_buffer= new short[__xlx_embedding_table__tmp_vec.size()];
  for (int i = 0; i < __xlx_embedding_table__tmp_vec.size(); ++i) {
    __xlx_embedding_table__input_buffer[i] = __xlx_embedding_table__tmp_vec[i].range(15, 0).to_uint64();
  }
  // DUT call
  token_embedding(__xlx_input_ids_output__input_buffer, __xlx_embedding_table__input_buffer, __xlx_offset_byte_param_input_ids, __xlx_offset_byte_param_embedding_table, __xlx_offset_byte_param_output, __xlx_apatb_param_token_count, __xlx_apatb_param_hidden_size, __xlx_apatb_param_vocab_size, __xlx_apatb_param_status);
// print __xlx_apatb_param_input_ids
  sc_bv<32>*__xlx_input_ids_output_buffer = new sc_bv<32>[__xlx_size_param_input_ids];
  for (int i = 0; i < __xlx_size_param_input_ids; ++i) {
    __xlx_input_ids_output_buffer[i] = __xlx_input_ids_output__input_buffer[i+__xlx_offset_param_input_ids];
  }
  for (int i = 0; i < __xlx_size_param_input_ids; ++i) {
    ((char*)__xlx_apatb_param_input_ids)[i*4+0] = __xlx_input_ids_output_buffer[i].range(7, 0).to_uint();
    ((char*)__xlx_apatb_param_input_ids)[i*4+1] = __xlx_input_ids_output_buffer[i].range(15, 8).to_uint();
    ((char*)__xlx_apatb_param_input_ids)[i*4+2] = __xlx_input_ids_output_buffer[i].range(23, 16).to_uint();
    ((char*)__xlx_apatb_param_input_ids)[i*4+3] = __xlx_input_ids_output_buffer[i].range(31, 24).to_uint();
  }
// print __xlx_apatb_param_output
  sc_bv<32>*__xlx_output_output_buffer = new sc_bv<32>[__xlx_size_param_output];
  for (int i = 0; i < __xlx_size_param_output; ++i) {
    __xlx_output_output_buffer[i] = __xlx_input_ids_output__input_buffer[i+__xlx_offset_param_output];
  }
  for (int i = 0; i < __xlx_size_param_output; ++i) {
    ((char*)__xlx_apatb_param_output)[i*4+0] = __xlx_output_output_buffer[i].range(7, 0).to_uint();
    ((char*)__xlx_apatb_param_output)[i*4+1] = __xlx_output_output_buffer[i].range(15, 8).to_uint();
    ((char*)__xlx_apatb_param_output)[i*4+2] = __xlx_output_output_buffer[i].range(23, 16).to_uint();
    ((char*)__xlx_apatb_param_output)[i*4+3] = __xlx_output_output_buffer[i].range(31, 24).to_uint();
  }
// print __xlx_apatb_param_embedding_table
  sc_bv<16>*__xlx_embedding_table_output_buffer = new sc_bv<16>[__xlx_size_param_embedding_table];
  for (int i = 0; i < __xlx_size_param_embedding_table; ++i) {
    __xlx_embedding_table_output_buffer[i] = __xlx_embedding_table__input_buffer[i+__xlx_offset_param_embedding_table];
  }
  for (int i = 0; i < __xlx_size_param_embedding_table; ++i) {
    ((char*)__xlx_apatb_param_embedding_table)[i*2+0] = __xlx_embedding_table_output_buffer[i].range(7, 0).to_uint();
    ((char*)__xlx_apatb_param_embedding_table)[i*2+1] = __xlx_embedding_table_output_buffer[i].range(15, 8).to_uint();
  }
}
