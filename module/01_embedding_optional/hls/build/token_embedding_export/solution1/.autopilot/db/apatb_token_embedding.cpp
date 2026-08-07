#include <systemc>
#include <iostream>
#include <cstdlib>
#include <cstddef>
#include <stdint.h>
#include "SysCFileHandler.h"
#include "ap_int.h"
#include "ap_fixed.h"
#include <complex>
#include <stdbool.h>
#include "autopilot_cbe.h"
#include "hls_stream.h"
#include "hls_half.h"
#include "hls_signal_handler.h"

using namespace std;
using namespace sc_core;
using namespace sc_dt;

// wrapc file define:
#define AUTOTB_TVIN_gmem_io "../tv/cdatafile/c.token_embedding.autotvin_gmem_io.dat"
#define AUTOTB_TVOUT_gmem_io "../tv/cdatafile/c.token_embedding.autotvout_gmem_io.dat"
// wrapc file define:
#define AUTOTB_TVIN_gmem_weight "../tv/cdatafile/c.token_embedding.autotvin_gmem_weight.dat"
#define AUTOTB_TVOUT_gmem_weight "../tv/cdatafile/c.token_embedding.autotvout_gmem_weight.dat"
// wrapc file define:
#define AUTOTB_TVIN_input_ids "../tv/cdatafile/c.token_embedding.autotvin_input_ids.dat"
#define AUTOTB_TVOUT_input_ids "../tv/cdatafile/c.token_embedding.autotvout_input_ids.dat"
// wrapc file define:
#define AUTOTB_TVIN_embedding_table "../tv/cdatafile/c.token_embedding.autotvin_embedding_table.dat"
#define AUTOTB_TVOUT_embedding_table "../tv/cdatafile/c.token_embedding.autotvout_embedding_table.dat"
// wrapc file define:
#define AUTOTB_TVIN_output "../tv/cdatafile/c.token_embedding.autotvin_output_r.dat"
#define AUTOTB_TVOUT_output "../tv/cdatafile/c.token_embedding.autotvout_output_r.dat"
// wrapc file define:
#define AUTOTB_TVIN_token_count "../tv/cdatafile/c.token_embedding.autotvin_token_count.dat"
#define AUTOTB_TVOUT_token_count "../tv/cdatafile/c.token_embedding.autotvout_token_count.dat"
// wrapc file define:
#define AUTOTB_TVIN_hidden_size "../tv/cdatafile/c.token_embedding.autotvin_hidden_size.dat"
#define AUTOTB_TVOUT_hidden_size "../tv/cdatafile/c.token_embedding.autotvout_hidden_size.dat"
// wrapc file define:
#define AUTOTB_TVIN_vocab_size "../tv/cdatafile/c.token_embedding.autotvin_vocab_size.dat"
#define AUTOTB_TVOUT_vocab_size "../tv/cdatafile/c.token_embedding.autotvout_vocab_size.dat"
// wrapc file define:
#define AUTOTB_TVIN_status "../tv/cdatafile/c.token_embedding.autotvin_status.dat"
#define AUTOTB_TVOUT_status "../tv/cdatafile/c.token_embedding.autotvout_status.dat"

#define INTER_TCL "../tv/cdatafile/ref.tcl"

// tvout file define:
#define AUTOTB_TVOUT_PC_gmem_io "../tv/rtldatafile/rtl.token_embedding.autotvout_gmem_io.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_gmem_weight "../tv/rtldatafile/rtl.token_embedding.autotvout_gmem_weight.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_input_ids "../tv/rtldatafile/rtl.token_embedding.autotvout_input_ids.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_embedding_table "../tv/rtldatafile/rtl.token_embedding.autotvout_embedding_table.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_output "../tv/rtldatafile/rtl.token_embedding.autotvout_output_r.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_token_count "../tv/rtldatafile/rtl.token_embedding.autotvout_token_count.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_hidden_size "../tv/rtldatafile/rtl.token_embedding.autotvout_hidden_size.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_vocab_size "../tv/rtldatafile/rtl.token_embedding.autotvout_vocab_size.dat"
// tvout file define:
#define AUTOTB_TVOUT_PC_status "../tv/rtldatafile/rtl.token_embedding.autotvout_status.dat"

class INTER_TCL_FILE {
  public:
INTER_TCL_FILE(const char* name) {
  mName = name; 
  gmem_io_depth = 0;
  gmem_weight_depth = 0;
  input_ids_depth = 0;
  embedding_table_depth = 0;
  output_depth = 0;
  token_count_depth = 0;
  hidden_size_depth = 0;
  vocab_size_depth = 0;
  status_depth = 0;
  trans_num =0;
}
~INTER_TCL_FILE() {
  mFile.open(mName);
  if (!mFile.good()) {
    cout << "Failed to open file ref.tcl" << endl;
    exit (1); 
  }
  string total_list = get_depth_list();
  mFile << "set depth_list {\n";
  mFile << total_list;
  mFile << "}\n";
  mFile << "set trans_num "<<trans_num<<endl;
  mFile.close();
}
string get_depth_list () {
  stringstream total_list;
  total_list << "{gmem_io " << gmem_io_depth << "}\n";
  total_list << "{gmem_weight " << gmem_weight_depth << "}\n";
  total_list << "{input_ids " << input_ids_depth << "}\n";
  total_list << "{embedding_table " << embedding_table_depth << "}\n";
  total_list << "{output_r " << output_depth << "}\n";
  total_list << "{token_count " << token_count_depth << "}\n";
  total_list << "{hidden_size " << hidden_size_depth << "}\n";
  total_list << "{vocab_size " << vocab_size_depth << "}\n";
  total_list << "{status " << status_depth << "}\n";
  return total_list.str();
}
void set_num (int num , int* class_num) {
  (*class_num) = (*class_num) > num ? (*class_num) : num;
}
void set_string(std::string list, std::string* class_list) {
  (*class_list) = list;
}
  public:
    int gmem_io_depth;
    int gmem_weight_depth;
    int input_ids_depth;
    int embedding_table_depth;
    int output_depth;
    int token_count_depth;
    int hidden_size_depth;
    int vocab_size_depth;
    int status_depth;
    int trans_num;
  private:
    ofstream mFile;
    const char* mName;
};

static void RTLOutputCheckAndReplacement(std::string &AESL_token, std::string PortName) {
  bool no_x = false;
  bool err = false;

  no_x = false;
  // search and replace 'X' with '0' from the 3rd char of token
  while (!no_x) {
    size_t x_found = AESL_token.find('X', 0);
    if (x_found != string::npos) {
      if (!err) { 
        cerr << "WARNING: [SIM 212-201] RTL produces unknown value 'X' on port" 
             << PortName << ", possible cause: There are uninitialized variables in the C design."
             << endl; 
        err = true;
      }
      AESL_token.replace(x_found, 1, "0");
    } else
      no_x = true;
  }
  no_x = false;
  // search and replace 'x' with '0' from the 3rd char of token
  while (!no_x) {
    size_t x_found = AESL_token.find('x', 2);
    if (x_found != string::npos) {
      if (!err) { 
        cerr << "WARNING: [SIM 212-201] RTL produces unknown value 'x' on port" 
             << PortName << ", possible cause: There are uninitialized variables in the C design."
             << endl; 
        err = true;
      }
      AESL_token.replace(x_found, 1, "0");
    } else
      no_x = true;
  }
}
struct __cosim_s2__ { char data[2]; };
struct __cosim_s4__ { char data[4]; };
extern "C" void token_embedding_hw_stub_wrapper(volatile void *, volatile void *, volatile void *, int, int, int, volatile void *);

extern "C" void apatb_token_embedding_hw(volatile void * __xlx_apatb_param_input_ids, volatile void * __xlx_apatb_param_embedding_table, volatile void * __xlx_apatb_param_output, int __xlx_apatb_param_token_count, int __xlx_apatb_param_hidden_size, int __xlx_apatb_param_vocab_size, volatile void * __xlx_apatb_param_status) {
  refine_signal_handler();
  fstream wrapc_switch_file_token;
  wrapc_switch_file_token.open(".hls_cosim_wrapc_switch.log");
  int AESL_i;
  if (wrapc_switch_file_token.good())
  {

    CodeState = ENTER_WRAPC_PC;
    static unsigned AESL_transaction_pc = 0;
    string AESL_token;
    string AESL_num;{
      static ifstream rtl_tv_out_file;
      if (!rtl_tv_out_file.is_open()) {
        rtl_tv_out_file.open(AUTOTB_TVOUT_PC_gmem_io);
        if (rtl_tv_out_file.good()) {
          rtl_tv_out_file >> AESL_token;
          if (AESL_token != "[[[runtime]]]")
            exit(1);
        }
      }
  
      if (rtl_tv_out_file.good()) {
        rtl_tv_out_file >> AESL_token; 
        rtl_tv_out_file >> AESL_num;  // transaction number
        if (AESL_token != "[[transaction]]") {
          cerr << "Unexpected token: " << AESL_token << endl;
          exit(1);
        }
        if (atoi(AESL_num.c_str()) == AESL_transaction_pc) {
          std::vector<sc_bv<32> > gmem_io_pc_buffer(16164);
          int i = 0;

          rtl_tv_out_file >> AESL_token; //data
          while (AESL_token != "[[/transaction]]"){

            RTLOutputCheckAndReplacement(AESL_token, "gmem_io");
  
            // push token into output port buffer
            if (AESL_token != "") {
              gmem_io_pc_buffer[i] = AESL_token.c_str();;
              i++;
            }
  
            rtl_tv_out_file >> AESL_token; //data or [[/transaction]]
            if (AESL_token == "[[[/runtime]]]" || rtl_tv_out_file.eof())
              exit(1);
          }
          if (i > 0) {{
            int i = 0;
            for (int j = 0, e = 36; j < e; j += 1, ++i) {((char*)__xlx_apatb_param_input_ids)[j*4+0] = gmem_io_pc_buffer[i].range(7, 0).to_int64();
((char*)__xlx_apatb_param_input_ids)[j*4+1] = gmem_io_pc_buffer[i].range(15, 8).to_int64();
((char*)__xlx_apatb_param_input_ids)[j*4+2] = gmem_io_pc_buffer[i].range(23, 16).to_int64();
((char*)__xlx_apatb_param_input_ids)[j*4+3] = gmem_io_pc_buffer[i].range(31, 24).to_int64();
}
            for (int j = 0, e = 16128; j < e; j += 1, ++i) {((char*)__xlx_apatb_param_output)[j*4+0] = gmem_io_pc_buffer[i].range(7, 0).to_int64();
((char*)__xlx_apatb_param_output)[j*4+1] = gmem_io_pc_buffer[i].range(15, 8).to_int64();
((char*)__xlx_apatb_param_output)[j*4+2] = gmem_io_pc_buffer[i].range(23, 16).to_int64();
((char*)__xlx_apatb_param_output)[j*4+3] = gmem_io_pc_buffer[i].range(31, 24).to_int64();
}}}
        } // end transaction
      } // end file is good
    } // end post check logic bolck
  {
      static ifstream rtl_tv_out_file;
      if (!rtl_tv_out_file.is_open()) {
        rtl_tv_out_file.open(AUTOTB_TVOUT_PC_status);
        if (rtl_tv_out_file.good()) {
          rtl_tv_out_file >> AESL_token;
          if (AESL_token != "[[[runtime]]]")
            exit(1);
        }
      }
  
      if (rtl_tv_out_file.good()) {
        rtl_tv_out_file >> AESL_token; 
        rtl_tv_out_file >> AESL_num;  // transaction number
        if (AESL_token != "[[transaction]]") {
          cerr << "Unexpected token: " << AESL_token << endl;
          exit(1);
        }
        if (atoi(AESL_num.c_str()) == AESL_transaction_pc) {
          std::vector<sc_bv<32> > status_pc_buffer(1);
          int i = 0;

          rtl_tv_out_file >> AESL_token; //data
          while (AESL_token != "[[/transaction]]"){

            RTLOutputCheckAndReplacement(AESL_token, "status");
  
            // push token into output port buffer
            if (AESL_token != "") {
              status_pc_buffer[i] = AESL_token.c_str();;
              i++;
            }
  
            rtl_tv_out_file >> AESL_token; //data or [[/transaction]]
            if (AESL_token == "[[[/runtime]]]" || rtl_tv_out_file.eof())
              exit(1);
          }
          if (i > 0) {((char*)__xlx_apatb_param_status)[0*4+0] = status_pc_buffer[0].range(7, 0).to_int64();
((char*)__xlx_apatb_param_status)[0*4+1] = status_pc_buffer[0].range(15, 8).to_int64();
((char*)__xlx_apatb_param_status)[0*4+2] = status_pc_buffer[0].range(23, 16).to_int64();
((char*)__xlx_apatb_param_status)[0*4+3] = status_pc_buffer[0].range(31, 24).to_int64();
}
        } // end transaction
      } // end file is good
    } // end post check logic bolck
  
    AESL_transaction_pc++;
    return ;
  }
static unsigned AESL_transaction;
static AESL_FILE_HANDLER aesl_fh;
static INTER_TCL_FILE tcl_file(INTER_TCL);
std::vector<char> __xlx_sprintf_buffer(1024);
CodeState = ENTER_WRAPC;
//gmem_io
aesl_fh.touch(AUTOTB_TVIN_gmem_io);
aesl_fh.touch(AUTOTB_TVOUT_gmem_io);
//gmem_weight
aesl_fh.touch(AUTOTB_TVIN_gmem_weight);
aesl_fh.touch(AUTOTB_TVOUT_gmem_weight);
//input_ids
aesl_fh.touch(AUTOTB_TVIN_input_ids);
aesl_fh.touch(AUTOTB_TVOUT_input_ids);
//embedding_table
aesl_fh.touch(AUTOTB_TVIN_embedding_table);
aesl_fh.touch(AUTOTB_TVOUT_embedding_table);
//output
aesl_fh.touch(AUTOTB_TVIN_output);
aesl_fh.touch(AUTOTB_TVOUT_output);
//token_count
aesl_fh.touch(AUTOTB_TVIN_token_count);
aesl_fh.touch(AUTOTB_TVOUT_token_count);
//hidden_size
aesl_fh.touch(AUTOTB_TVIN_hidden_size);
aesl_fh.touch(AUTOTB_TVOUT_hidden_size);
//vocab_size
aesl_fh.touch(AUTOTB_TVIN_vocab_size);
aesl_fh.touch(AUTOTB_TVOUT_vocab_size);
//status
aesl_fh.touch(AUTOTB_TVIN_status);
aesl_fh.touch(AUTOTB_TVOUT_status);
CodeState = DUMP_INPUTS;
unsigned __xlx_offset_byte_param_input_ids = 0;
unsigned __xlx_offset_byte_param_output = 0;
// print gmem_io Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_gmem_io, __xlx_sprintf_buffer.data());
  {  __xlx_offset_byte_param_input_ids = 0*4;
  if (__xlx_apatb_param_input_ids) {
    for (int j = 0  - 0, e = 36 - 0; j != e; ++j) {
sc_bv<32> __xlx_tmp_lv = ((int*)__xlx_apatb_param_input_ids)[j];

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_gmem_io, s.append("\n")); 
      }
  }
  __xlx_offset_byte_param_output = 36*4;
  if (__xlx_apatb_param_output) {
    for (int j = 0  - 0, e = 16128 - 0; j != e; ++j) {
sc_bv<32> __xlx_tmp_lv = ((int*)__xlx_apatb_param_output)[j];

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_gmem_io, s.append("\n")); 
      }
  }
}
  tcl_file.set_num(16164, &tcl_file.gmem_io_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_gmem_io, __xlx_sprintf_buffer.data());
}
unsigned __xlx_offset_byte_param_embedding_table = 0;
// print gmem_weight Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_gmem_weight, __xlx_sprintf_buffer.data());
  {  __xlx_offset_byte_param_embedding_table = 0*2;
  if (__xlx_apatb_param_embedding_table) {
    for (int j = 0  - 0, e = 136134656 - 0; j != e; ++j) {
sc_bv<16> __xlx_tmp_lv = ((short*)__xlx_apatb_param_embedding_table)[j];

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_gmem_weight, s.append("\n")); 
      }
  }
}
  tcl_file.set_num(136134656, &tcl_file.gmem_weight_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_gmem_weight, __xlx_sprintf_buffer.data());
}
// print input_ids Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_input_ids, __xlx_sprintf_buffer.data());
  {
    sc_bv<64> __xlx_tmp_lv = __xlx_offset_byte_param_input_ids;

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_input_ids, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.input_ids_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_input_ids, __xlx_sprintf_buffer.data());
}
// print embedding_table Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_embedding_table, __xlx_sprintf_buffer.data());
  {
    sc_bv<64> __xlx_tmp_lv = __xlx_offset_byte_param_embedding_table;

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_embedding_table, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.embedding_table_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_embedding_table, __xlx_sprintf_buffer.data());
}
// print output Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_output, __xlx_sprintf_buffer.data());
  {
    sc_bv<64> __xlx_tmp_lv = __xlx_offset_byte_param_output;

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_output, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.output_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_output, __xlx_sprintf_buffer.data());
}
// print token_count Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_token_count, __xlx_sprintf_buffer.data());
  {
    sc_bv<32> __xlx_tmp_lv = *((int*)&__xlx_apatb_param_token_count);

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_token_count, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.token_count_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_token_count, __xlx_sprintf_buffer.data());
}
// print hidden_size Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_hidden_size, __xlx_sprintf_buffer.data());
  {
    sc_bv<32> __xlx_tmp_lv = *((int*)&__xlx_apatb_param_hidden_size);

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_hidden_size, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.hidden_size_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_hidden_size, __xlx_sprintf_buffer.data());
}
// print vocab_size Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_vocab_size, __xlx_sprintf_buffer.data());
  {
    sc_bv<32> __xlx_tmp_lv = *((int*)&__xlx_apatb_param_vocab_size);

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_vocab_size, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.vocab_size_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_vocab_size, __xlx_sprintf_buffer.data());
}
// print status Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVIN_status, __xlx_sprintf_buffer.data());
  {
    sc_bv<32> __xlx_tmp_lv = *((int*)__xlx_apatb_param_status);

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVIN_status, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.status_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVIN_status, __xlx_sprintf_buffer.data());
}
CodeState = CALL_C_DUT;
token_embedding_hw_stub_wrapper(__xlx_apatb_param_input_ids, __xlx_apatb_param_embedding_table, __xlx_apatb_param_output, __xlx_apatb_param_token_count, __xlx_apatb_param_hidden_size, __xlx_apatb_param_vocab_size, __xlx_apatb_param_status);
CodeState = DUMP_OUTPUTS;
// print gmem_io Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVOUT_gmem_io, __xlx_sprintf_buffer.data());
  {  __xlx_offset_byte_param_input_ids = 0*4;
  if (__xlx_apatb_param_input_ids) {
    for (int j = 0  - 0, e = 36 - 0; j != e; ++j) {
sc_bv<32> __xlx_tmp_lv = ((int*)__xlx_apatb_param_input_ids)[j];

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVOUT_gmem_io, s.append("\n")); 
      }
  }
  __xlx_offset_byte_param_output = 36*4;
  if (__xlx_apatb_param_output) {
    for (int j = 0  - 0, e = 16128 - 0; j != e; ++j) {
sc_bv<32> __xlx_tmp_lv = ((int*)__xlx_apatb_param_output)[j];

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVOUT_gmem_io, s.append("\n")); 
      }
  }
}
  tcl_file.set_num(16164, &tcl_file.gmem_io_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVOUT_gmem_io, __xlx_sprintf_buffer.data());
}
// print status Transactions
{
  sprintf(__xlx_sprintf_buffer.data(), "[[transaction]] %d\n", AESL_transaction);
  aesl_fh.write(AUTOTB_TVOUT_status, __xlx_sprintf_buffer.data());
  {
    sc_bv<32> __xlx_tmp_lv = *((int*)__xlx_apatb_param_status);

    std::string s(__xlx_tmp_lv.to_string(SC_HEX));
    aesl_fh.write(AUTOTB_TVOUT_status, s.append("\n")); 
  }
  tcl_file.set_num(1, &tcl_file.status_depth);
  sprintf(__xlx_sprintf_buffer.data(), "[[/transaction]] \n");
  aesl_fh.write(AUTOTB_TVOUT_status, __xlx_sprintf_buffer.data());
}
CodeState = DELETE_CHAR_BUFFERS;
AESL_transaction++;
tcl_file.set_num(AESL_transaction , &tcl_file.trans_num);
}
