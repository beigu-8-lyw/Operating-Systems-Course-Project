#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "net.h"

// a received UDP packet queued for recv(). p->buf points to the
// whole ethernet frame containing the packet.
struct udp_pkt
{
  struct udp_pkt *next;
  char *buf;
};
struct udp_pkt_queue
{
  struct udp_pkt* head;
  struct udp_pkt* tail;
};


// a bound UDP port. udp_queue holds packets that have arrived
// but not yet been consumed by recv().
struct sock
{
  int lport;               // local port number
  struct udp_pkt_queue udp_queue;   // queue of received UDP packets
  struct spinlock lock;    // protects udp_queue
  struct sock *next;       // next socket in the list
};

// xv6's ethernet and IP addresses
static uint8 local_mac[ETHADDR_LEN] = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x56 };
static uint32 local_ip = MAKE_IP_ADDR(10, 0, 2, 15);

// qemu host's ethernet address.
static uint8 host_mac[ETHADDR_LEN] = { 0x52, 0x55, 0x0a, 0x00, 0x02, 0x02 };

static struct spinlock netlock;
// list of sockets with a bound local port; protected by netlock.
static struct sock *sockets;

void
netinit(void)
{
  initlock(&netlock, "netlock");
}

// look up the socket bound to port; returns 0 if none.
// caller must hold netlock.
static struct sock *
socklookup(int port)
{
  struct sock *s;

  for(s = sockets; s; s = s->next)
    if(s->lport == port)
      return s;
  return 0;
}


//
// bind(int port)
// prepare to receive UDP packets address to the port,
// i.e. allocate any queues &c needed.
//
uint64
sys_bind(void)
{
  int port;
  struct sock *s;

  argint(0, &port);

  // allocate and initialize the socket outside netlock,
  // so kalloc() doesn't run while holding a lock.
  s = kalloc();
  if(s == 0)
    return -1;
  initlock(&s->lock, "sock");
  s->lport = port;
  s->udp_queue.head = 0;
  s->udp_queue.tail = 0;

  acquire(&netlock);
  if(socklookup(port) != 0){
    // this port is already bound.
    release(&netlock);
    kfree(s);
    return -1;
  }
  //查询已经bind的端口链表，sockets为头指针
  s->next = sockets;
  sockets = s;
  release(&netlock);

  return 0;
}

//
// unbind(int port)
// release any resources previously created by bind(port);
// from now on UDP packets addressed to port should be dropped.
//
uint64
sys_unbind(void)
{
  //
  // Optional: Your code here.
  //

  return 0;
}

//
// recv(int dport, int *src, short *sport, char *buf, int maxlen)
// if there's a received UDP packet already queued that was
// addressed to dport, then return it.
// otherwise wait for such a packet.
//
// sets *src to the IP source address.
// sets *sport to the UDP source port.
// copies up to maxlen bytes of UDP payload to buf.
// returns the number of bytes copied,
// and -1 if there was an error.
//
// dport, *src, and *sport are host byte order.
// bind(dport) must previously have been called.
//
uint64
sys_recv(void)
{
  //
  // Your code here.
  //
  int dst_port;
  uint64 src_ip_addr;
  uint64 src_port_addr;
  uint64 buf_addr;
  int maxlen;
  struct sock* s;
  struct udp_pkt *p;
  argint(0,&dst_port);
  argaddr(1,&src_ip_addr);
  argaddr(2,&src_port_addr);
  argaddr(3,&buf_addr);
  argint(4,&maxlen);
  acquire(&netlock);
  s=socklookup(dst_port);
  release(&netlock);
  if(s==0)
    return -1;
  acquire(&s->lock);
  while (s->udp_queue.head==0)
  {
    if(myproc()->killed)
    {
      release(&s->lock);
      return -1;
    }
    sleep(s,&s->lock);
  }
  // take the earliest packet off the head of the FIFO queue.
  p=s->udp_queue.head;
  s->udp_queue.head=p->next;
  if(s->udp_queue.head==0)
    s->udp_queue.tail=0;
  release(&s->lock);

  struct eth *eth =(struct eth*)(p->buf);
  struct ip *ip =(struct ip*)(eth+1);
  struct udp *udp =(struct udp*)(ip+1);
  uint32 src =ntohl(ip->ip_src);
  uint16 sport=ntohs(udp->sport);
  int len=ntohs(udp->ulen)-sizeof(struct udp);
  if(len>maxlen)
    len=maxlen;
  if(copyout(myproc()->pagetable,buf_addr,(char*)(udp+1),len) <0 ||
     copyout(myproc()->pagetable,src_ip_addr,(char*)&src,sizeof(src))<0 ||
     copyout(myproc()->pagetable,src_port_addr,(char*)&sport,sizeof(sport))<0)
  {
    kfree(p->buf);
    kfree(p);
    return -1;
  }
  kfree(p->buf);
  kfree(p);
  return len;
}

// This code is lifted from FreeBSD's ping.c, and is copyright by the Regents
// of the University of California.
static unsigned short
in_cksum(const unsigned char *addr, int len)
{
  int nleft = len;
  const unsigned short *w = (const unsigned short *)addr;
  unsigned int sum = 0;
  unsigned short answer = 0;

  /*
   * Our algorithm is simple, using a 32 bit accumulator (sum), we add
   * sequential 16 bit words to it, and at the end, fold back all the
   * carry bits from the top 16 bits into the lower 16 bits.
   */
  while (nleft > 1)  {
    sum += *w++;
    nleft -= 2;
  }

  /* mop up an odd byte, if necessary */
  if (nleft == 1) {
    *(unsigned char *)(&answer) = *(const unsigned char *)w;
    sum += answer;
  }

  /* add back carry outs from top 16 bits to low 16 bits */
  sum = (sum & 0xffff) + (sum >> 16);
  sum += (sum >> 16);
  /* guaranteed now that the lower 16 bits of sum are correct */

  answer = ~sum; /* truncate to 16 bits */
  return answer;
}

//
// send(int sport, int dst, int dport, char *buf, int len)
//
uint64
sys_send(void)
{
  struct proc *p = myproc();
  int sport;
  int dst;
  int dport;
  uint64 bufaddr;
  int len;

  argint(0, &sport);
  argint(1, &dst);
  argint(2, &dport);
  argaddr(3, &bufaddr);
  argint(4, &len);

  int total = len + sizeof(struct eth) + sizeof(struct ip) + sizeof(struct udp);
  if(total > PGSIZE)
    return -1;

  char *buf = kalloc();
  if(buf == 0){
    printf("sys_send: kalloc failed\n");
    return -1;
  }
  memset(buf, 0, PGSIZE);

  struct eth *eth = (struct eth *) buf;
  memmove(eth->dhost, host_mac, ETHADDR_LEN);
  memmove(eth->shost, local_mac, ETHADDR_LEN);
  eth->type = htons(ETHTYPE_IP);

  struct ip *ip = (struct ip *)(eth + 1);
  ip->ip_vhl = 0x45; // version 4, header length 4*5
  ip->ip_tos = 0;
  ip->ip_len = htons(sizeof(struct ip) + sizeof(struct udp) + len);
  ip->ip_id = 0;
  ip->ip_off = 0;
  ip->ip_ttl = 100;
  ip->ip_p = IPPROTO_UDP;
  ip->ip_src = htonl(local_ip);
  ip->ip_dst = htonl(dst);
  ip->ip_sum = in_cksum((unsigned char *)ip, sizeof(*ip));

  struct udp *udp = (struct udp *)(ip + 1);
  udp->sport = htons(sport);
  udp->dport = htons(dport);
  udp->ulen = htons(len + sizeof(struct udp));

  char *payload = (char *)(udp + 1);
  if(copyin(p->pagetable, payload, bufaddr, len) < 0){
    kfree(buf);
    printf("send: copyin failed\n");
    return -1;
  }

  if(e1000_transmit(buf, total) < 0){
    // no descriptor available; the e1000 didn't take ownership,
    // so free the buffer ourselves and report failure.
    kfree(buf);
    return -1;
  }

  return 0;
}

void
ip_rx(char *buf, int len)
{
  // don't delete this printf; make grade depends on it.
  static int seen_ip = 0;
  if(seen_ip == 0)
    printf("ip_rx: received an IP packet\n");
  seen_ip = 1;

  //
  // Your code here.
  //
  if(len<sizeof(struct eth)+sizeof(struct ip)+sizeof(struct udp))
  {
    kfree(buf);
    return;
  }

  struct eth *eth=(struct eth*)buf;
  struct ip *ip=(struct ip*)(eth+1);
  struct udp *udp=(struct udp*)(ip+1); 
  if(ip->ip_p!=IPPROTO_UDP)
  {
    kfree(buf);
    return;
  }
  uint16 dport = ntohs(udp->dport);   // 大端 → 主机序

  // allocate the queue node before taking any lock.
  struct udp_pkt *p = kalloc();
  if(p == 0){
    kfree(buf);
    return;
  }
  p->buf = buf;      // 整帧交给队列节点
  p->next = 0;

  acquire(&netlock);
  struct sock *s = socklookup(dport);
  release(&netlock);
  if(s == 0){
    // nobody bound this port; discard the packet.
    kfree(p);
    kfree(buf);
    return;
  }

  // append to the tail so recv() sees packets in arrival order,
  // but limit the queue length so that a flood of packets
  // can't consume all of memory.
  acquire(&s->lock);
  int n = 0;
  for(struct udp_pkt *q = s->udp_queue.head; q; q = q->next)
    n++;
  if(n >= 16){
    // the queue is full; discard this packet.
    release(&s->lock);
    kfree(p);
    kfree(buf);
    return;
  }
  if(s->udp_queue.tail)
    s->udp_queue.tail->next = p;
  else
    s->udp_queue.head = p;
  s->udp_queue.tail = p;
  wakeup(s);   // 唤醒睡眠中的 recv
  release(&s->lock);
}

//
// send an ARP reply packet to tell qemu to map
// xv6's ip address to its ethernet address.
// this is the bare minimum needed to persuade
// qemu to send IP packets to xv6; the real ARP
// protocol is more complex.
//
void
arp_rx(char *inbuf)
{
  static int seen_arp = 0;

  if(seen_arp){
    kfree(inbuf);
    return;
  }
  printf("arp_rx: received an ARP packet\n");
  seen_arp = 1;

  struct eth *ineth = (struct eth *) inbuf;
  struct arp *inarp = (struct arp *) (ineth + 1);

  char *buf = kalloc();
  if(buf == 0)
    panic("send_arp_reply");
  
  struct eth *eth = (struct eth *) buf;
  memmove(eth->dhost, ineth->shost, ETHADDR_LEN); // ethernet destination = query source
  memmove(eth->shost, local_mac, ETHADDR_LEN); // ethernet source = xv6's ethernet address
  eth->type = htons(ETHTYPE_ARP);

  struct arp *arp = (struct arp *)(eth + 1);
  arp->hrd = htons(ARP_HRD_ETHER);
  arp->pro = htons(ETHTYPE_IP);
  arp->hln = ETHADDR_LEN;
  arp->pln = sizeof(uint32);
  arp->op = htons(ARP_OP_REPLY);

  memmove(arp->sha, local_mac, ETHADDR_LEN);
  arp->sip = htonl(local_ip);
  memmove(arp->tha, ineth->shost, ETHADDR_LEN);
  arp->tip = inarp->sip;

  if(e1000_transmit(buf, sizeof(*eth) + sizeof(*arp)) < 0)
    kfree(buf);

  kfree(inbuf);
}

void
net_rx(char *buf, int len)
{
  struct eth *eth = (struct eth *) buf;

  if(len >= sizeof(struct eth) + sizeof(struct arp) &&
     ntohs(eth->type) == ETHTYPE_ARP){
    arp_rx(buf);
  } else if(len >= sizeof(struct eth) + sizeof(struct ip) &&
     ntohs(eth->type) == ETHTYPE_IP){
    ip_rx(buf, len);
  } else {
    kfree(buf);
  }
}
