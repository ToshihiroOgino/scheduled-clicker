#ifndef IR_H_
#define IR_H_

extern const int TOGGLE_SIGNAL[];
extern const int TOGGLE_SIGNAL_LENGTH;

void init_ir();
int ir_play_signal();
void ir_scan_signal();

#endif /* IR_H_ */
