#ifndef SSA_SLAVE_LEDGE_ROUTE_H
#define SSA_SLAVE_LEDGE_ROUTE_H
/* Caller supplies consecutive live positions and rejects discontinuities.
 * Enter 66, then 47; intermediate sectors are deliberately unrestricted. */
static int ssa_slave_ledge_route(unsigned *armed,int before,int after){
    if(before!=66 && after==66)*armed=1;
    if(*armed && after==47){*armed=0;return 1;}
    return 0;
}
#endif
