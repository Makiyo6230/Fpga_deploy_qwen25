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
extern "C" void rmsnorm_layer0_prefill(short*, short*, short*, int, int, int, float);
extern "C" void apatb_rmsnorm_layer0_prefill_hw(volatile void * __xlx_apatb_param_input, volatile void * __xlx_apatb_param_weight, volatile void * __xlx_apatb_param_output, float __xlx_apatb_param_eps) {
  // Collect __xlx_input__tmp_vec
  vector<sc_bv<16> >__xlx_input__tmp_vec;
  for (int j = 0, e = 32256; j != e; ++j) {
    sc_bv<16> _xlx_tmp_sc;
    _xlx_tmp_sc.range(7, 0) = ((char*)__xlx_apatb_param_input)[j*2+0];
    _xlx_tmp_sc.range(15, 8) = ((char*)__xlx_apatb_param_input)[j*2+1];
    __xlx_input__tmp_vec.push_back(_xlx_tmp_sc);
  }
  int __xlx_size_param_input = 32256;
  int __xlx_offset_param_input = 0;
  int __xlx_offset_byte_param_input = 0*2;
  short* __xlx_input__input_buffer= new short[__xlx_input__tmp_vec.size()];
  for (int i = 0; i < __xlx_input__tmp_vec.size(); ++i) {
    __xlx_input__input_buffer[i] = __xlx_input__tmp_vec[i].range(15, 0).to_uint64();
  }
  // Collect __xlx_weight__tmp_vec
  vector<sc_bv<16> >__xlx_weight__tmp_vec;
  for (int j = 0, e = 896; j != e; ++j) {
    sc_bv<16> _xlx_tmp_sc;
    _xlx_tmp_sc.range(7, 0) = ((char*)__xlx_apatb_param_weight)[j*2+0];
    _xlx_tmp_sc.range(15, 8) = ((char*)__xlx_apatb_param_weight)[j*2+1];
    __xlx_weight__tmp_vec.push_back(_xlx_tmp_sc);
  }
  int __xlx_size_param_weight = 896;
  int __xlx_offset_param_weight = 0;
  int __xlx_offset_byte_param_weight = 0*2;
  short* __xlx_weight__input_buffer= new short[__xlx_weight__tmp_vec.size()];
  for (int i = 0; i < __xlx_weight__tmp_vec.size(); ++i) {
    __xlx_weight__input_buffer[i] = __xlx_weight__tmp_vec[i].range(15, 0).to_uint64();
  }
  // Collect __xlx_output__tmp_vec
  vector<sc_bv<16> >__xlx_output__tmp_vec;
  for (int j = 0, e = 32256; j != e; ++j) {
    sc_bv<16> _xlx_tmp_sc;
    _xlx_tmp_sc.range(7, 0) = ((char*)__xlx_apatb_param_output)[j*2+0];
    _xlx_tmp_sc.range(15, 8) = ((char*)__xlx_apatb_param_output)[j*2+1];
    __xlx_output__tmp_vec.push_back(_xlx_tmp_sc);
  }
  int __xlx_size_param_output = 32256;
  int __xlx_offset_param_output = 0;
  int __xlx_offset_byte_param_output = 0*2;
  short* __xlx_output__input_buffer= new short[__xlx_output__tmp_vec.size()];
  for (int i = 0; i < __xlx_output__tmp_vec.size(); ++i) {
    __xlx_output__input_buffer[i] = __xlx_output__tmp_vec[i].range(15, 0).to_uint64();
  }
  // DUT call
  rmsnorm_layer0_prefill(__xlx_input__input_buffer, __xlx_weight__input_buffer, __xlx_output__input_buffer, __xlx_offset_byte_param_input, __xlx_offset_byte_param_weight, __xlx_offset_byte_param_output, __xlx_apatb_param_eps);
// print __xlx_apatb_param_input
  sc_bv<16>*__xlx_input_output_buffer = new sc_bv<16>[__xlx_size_param_input];
  for (int i = 0; i < __xlx_size_param_input; ++i) {
    __xlx_input_output_buffer[i] = __xlx_input__input_buffer[i+__xlx_offset_param_input];
  }
  for (int i = 0; i < __xlx_size_param_input; ++i) {
    ((char*)__xlx_apatb_param_input)[i*2+0] = __xlx_input_output_buffer[i].range(7, 0).to_uint();
    ((char*)__xlx_apatb_param_input)[i*2+1] = __xlx_input_output_buffer[i].range(15, 8).to_uint();
  }
// print __xlx_apatb_param_weight
  sc_bv<16>*__xlx_weight_output_buffer = new sc_bv<16>[__xlx_size_param_weight];
  for (int i = 0; i < __xlx_size_param_weight; ++i) {
    __xlx_weight_output_buffer[i] = __xlx_weight__input_buffer[i+__xlx_offset_param_weight];
  }
  for (int i = 0; i < __xlx_size_param_weight; ++i) {
    ((char*)__xlx_apatb_param_weight)[i*2+0] = __xlx_weight_output_buffer[i].range(7, 0).to_uint();
    ((char*)__xlx_apatb_param_weight)[i*2+1] = __xlx_weight_output_buffer[i].range(15, 8).to_uint();
  }
// print __xlx_apatb_param_output
  sc_bv<16>*__xlx_output_output_buffer = new sc_bv<16>[__xlx_size_param_output];
  for (int i = 0; i < __xlx_size_param_output; ++i) {
    __xlx_output_output_buffer[i] = __xlx_output__input_buffer[i+__xlx_offset_param_output];
  }
  for (int i = 0; i < __xlx_size_param_output; ++i) {
    ((char*)__xlx_apatb_param_output)[i*2+0] = __xlx_output_output_buffer[i].range(7, 0).to_uint();
    ((char*)__xlx_apatb_param_output)[i*2+1] = __xlx_output_output_buffer[i].range(15, 8).to_uint();
  }
}
